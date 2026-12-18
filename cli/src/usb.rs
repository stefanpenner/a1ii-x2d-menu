use crate::senser::{senser_authenticate, senser_start, Transport, SENSER_PIDS, SONY_VID};
use rusb::{Context, DeviceHandle, Direction, TransferType, UsbContext};
use std::time::{Duration, Instant};

const USB_CLASS_MSC: u8 = 0x08;
const USB_CLASS_VENDOR: u8 = 0xFF;
const IO_TIMEOUT: Duration = Duration::from_secs(5);

pub struct SonyUsbInfo {
    pub pid: u16,
    pub is_service: bool,
    pub product: String,
}

pub struct RusbTransport {
    handle: DeviceHandle<Context>,
    pid: u16,
    ep_in: u8,
    ep_out: u8,
}

impl RusbTransport {
    fn open_device(
        dev: rusb::Device<Context>,
        pid: u16,
        detach_kernel: bool,
    ) -> Result<Self, String> {
        let cfg = dev
            .active_config_descriptor()
            .map_err(|e| format!("failed to read USB config descriptor: {e}"))?;
        let mut ep_in = None;
        let mut ep_out = None;
        for iface in cfg.interfaces() {
            if iface.number() == 0 {
                if let Some(desc) = iface.descriptors().next() {
                    for ep in desc.endpoint_descriptors() {
                        if ep.transfer_type() == TransferType::Bulk {
                            match ep.direction() {
                                Direction::In if ep_in.is_none() => ep_in = Some(ep.address()),
                                Direction::Out if ep_out.is_none() => ep_out = Some(ep.address()),
                                _ => {}
                            }
                        }
                    }
                }
            }
        }
        let ep_in = ep_in.ok_or("no USB Bulk IN endpoint found")?;
        let ep_out = ep_out.ok_or("no USB Bulk OUT endpoint found")?;

        let handle = dev.open().map_err(|e| {
            if cfg!(target_os = "macos") {
                format!("cannot open Sony USB device ({e}). On macOS, run with `sudo`.")
            } else {
                format!("cannot open Sony USB device ({e})")
            }
        })?;

        if detach_kernel {
            if let Ok(true) = handle.kernel_driver_active(0) {
                handle.detach_kernel_driver(0).map_err(|e| {
                    if cfg!(target_os = "macos") {
                        format!(
                            "macOS refused to release the camera's Mass Storage driver ({e}). Run with `sudo` and close Photos/Finder."
                        )
                    } else {
                        format!("could not detach kernel driver ({e})")
                    }
                })?;
            }
        }

        handle
            .claim_interface(0)
            .map_err(|e| format!("could not claim USB interface 0 ({e})"))?;

        Ok(Self {
            handle,
            pid,
            ep_in,
            ep_out,
        })
    }

    fn scsi_inquiry_sony(&mut self) -> Result<(String, String), String> {
        // Standard USB MSC BBB INQUIRY (0x12), 36 bytes
        let mut cbw = [0u8; 31];
        cbw[0..4].copy_from_slice(b"USBC");
        cbw[4..8].copy_from_slice(&1u32.to_le_bytes());
        cbw[8..12].copy_from_slice(&36u32.to_le_bytes());
        cbw[12] = 0x80; // IN
        cbw[13] = 0;    // LUN
        cbw[14] = 6;    // CDB len
        cbw[15] = 0x12; // INQUIRY
        cbw[19] = 36;
        self.write_bulk(&cbw)?;
        let data = self.read_bulk(36)?;
        let csw = self.read_bulk(13)?;
        if data.len() < 32 || csw.len() < 13 || &csw[0..4] != b"USBS" || csw[12] != 0 {
            return Err("SCSI INQUIRY failed on Mass Storage device".into());
        }
        let vendor = String::from_utf8_lossy(&data[8..16]).trim().to_string();
        let product = String::from_utf8_lossy(&data[16..32]).trim().to_string();
        Ok((vendor, product))
    }
}

impl Drop for RusbTransport {
    fn drop(&mut self) {
        let _ = self.handle.release_interface(0);
    }
}

impl Transport for RusbTransport {
    fn usb_id(&self) -> (u16, u16) {
        (SONY_VID, self.pid)
    }

    fn write_bulk(&mut self, data: &[u8]) -> Result<(), String> {
        let mut off = 0;
        while off < data.len() {
            let n = self
                .handle
                .write_bulk(self.ep_out, &data[off..], IO_TIMEOUT)
                .map_err(|e| format!("USB bulk write failed: {e}"))?;
            if n == 0 {
                return Err("USB bulk write transferred 0 bytes".into());
            }
            off += n;
        }
        Ok(())
    }

    fn read_bulk(&mut self, len: usize) -> Result<Vec<u8>, String> {
        let mut buf = vec![0u8; len];
        let n = self
            .handle
            .read_bulk(self.ep_in, &mut buf, IO_TIMEOUT)
            .map_err(|e| format!("USB bulk read failed: {e}"))?;
        buf.truncate(n);
        Ok(buf)
    }

    fn vendor_request_out(&mut self, request: u8, value: u16, index: u16) -> Result<(), String> {
        // CTRL_OUT | CTRL_TYPE_VENDOR | CTRL_RECIPIENT_OTHER = 0x43
        self.handle
            .write_control(0x43, request, value, index, &[], IO_TIMEOUT)
            .map(|_| ())
            .map_err(|e| format!("USB vendor request failed: {e}"))
    }
}

fn find_sony_devices(ctx: &Context) -> Result<(Vec<(rusb::Device<Context>, u16)>, Vec<(rusb::Device<Context>, u16)>), String> {
    let list = ctx
        .devices()
        .map_err(|e| format!("failed to enumerate USB devices: {e}"))?;
    let mut msc = Vec::new();
    let mut senser = Vec::new();
    for dev in list.iter() {
        let Ok(desc) = dev.device_descriptor() else { continue };
        if desc.vendor_id() != SONY_VID {
            continue;
        }
        let pid = desc.product_id();
        let Ok(cfg) = dev.active_config_descriptor() else { continue };
        let iface0_class = cfg
            .interfaces()
            .next()
            .and_then(|i| i.descriptors().next())
            .map(|d| d.class_code());
        match iface0_class {
            Some(USB_CLASS_MSC) => msc.push((dev, pid)),
            Some(USB_CLASS_VENDOR) if SENSER_PIDS.contains(&pid) => senser.push((dev, pid)),
            _ => {}
        }
    }
    Ok((msc, senser))
}

pub fn list_sony_devices() -> Result<Vec<SonyUsbInfo>, String> {
    let ctx = Context::new().map_err(|e| format!("libusb init failed: {e}"))?;
    let (msc, senser) = find_sony_devices(&ctx)?;
    let mut out = Vec::new();
    for (dev, pid) in msc {
        let product = dev
            .open()
            .ok()
            .and_then(|h| {
                let d = dev.device_descriptor().ok()?;
                h.read_product_string_ascii(&d).ok()
            })
            .unwrap_or_else(|| "Sony Mass Storage".into());
        out.push(SonyUsbInfo {
            pid,
            is_service: false,
            product,
        });
    }
    for (dev, pid) in senser {
        let product = dev
            .open()
            .ok()
            .and_then(|h| {
                let d = dev.device_descriptor().ok()?;
                h.read_product_string_ascii(&d).ok()
            })
            .unwrap_or_else(|| "Sony Service Mode".into());
        out.push(SonyUsbInfo {
            pid,
            is_service: true,
            product,
        });
    }
    Ok(out)
}

#[cfg(target_os = "macos")]
fn unmount_macos_sony_disks() -> Result<(), String> {
    use std::process::Command;

    // Require root before taking over macOS Mass Storage driver
    let euid = Command::new("id")
        .arg("-u")
        .output()
        .ok()
        .and_then(|o| String::from_utf8(o.stdout).ok())
        .and_then(|s| s.trim().parse::<u32>().ok())
        .unwrap_or(1);
    if euid != 0 {
        return Err(
            "macOS holds the camera with its Mass Storage driver. Re-run with `sudo a1ii-menu ...`."
                .into(),
        );
    }

    // Parse Sony whole-disk BSD names via `ioreg` so mounted SD cards are safely unmounted first
    let out = Command::new("ioreg")
        .args(["-r", "-c", "IOUSBHostDevice", "-l", "-w", "0"])
        .output()
        .map_err(|e| format!("failed to run ioreg: {e}"))?;
    let text = String::from_utf8_lossy(&out.stdout);

    let mut in_sony = false;
    let mut sony_indent = 0usize;
    let mut disks = Vec::new();
    let mut saw_whole = false;
    for line in text.lines() {
        let indent = line.find("+-o ").unwrap_or(usize::MAX);
        if indent != usize::MAX {
            if in_sony && indent <= sony_indent {
                in_sony = false;
            }
            saw_whole = false;
        }
        if line.contains("\"idVendor\" = 1356") {
            in_sony = true;
            sony_indent = line.find('"').unwrap_or(0).saturating_sub(2);
        }
        if in_sony {
            if line.contains("\"Whole\" = Yes") {
                saw_whole = true;
            }
            if saw_whole && line.contains("\"BSD Name\" = \"disk") {
                if let Some(q0) = line.rfind("= \"") {
                    let rest = &line[q0 + 3..];
                    if let Some(q1) = rest.find('"') {
                        let d = rest[..q1].to_string();
                        if !disks.contains(&d) {
                            disks.push(d);
                        }
                    }
                }
            }
        }
    }

    for disk in disks {
        let res = Command::new("diskutil")
            .args(["unmountDisk", &format!("/dev/{disk}")])
            .output()
            .map_err(|e| format!("failed to run diskutil: {e}"))?;
        if !res.status.success() {
            let msg = String::from_utf8_lossy(&res.stderr).trim().to_string();
            return Err(format!(
                "could not unmount camera memory card /dev/{disk} ({msg}). Close Finder/Photos and try again."
            ));
        }
        println!("Unmounted camera card (/dev/{disk})");
    }
    Ok(())
}

#[cfg(not(target_os = "macos"))]
fn unmount_macos_sony_disks() -> Result<(), String> {
    Ok(())
}

pub fn connect_service_mode() -> Result<RusbTransport, String> {
    let ctx = Context::new().map_err(|e| format!("libusb init failed: {e}"))?;
    let (mut msc, mut senser) = find_sony_devices(&ctx)?;
    if msc.len() + senser.len() != 1 {
        return Err(format!(
            "found {} Sony Mass Storage and {} Sony service device(s); connect exactly one α1 II in USB Mass Storage (MSC) mode.",
            msc.len(),
            senser.len()
        ));
    }

    if let Some((dev, pid)) = msc.pop() {
        unmount_macos_sony_disks()?;
        let mut tr = RusbTransport::open_device(dev, pid, true)?;
        let (vendor, model) = tr.scsi_inquiry_sony()?;
        println!("Found {vendor} {model} in Mass Storage mode (054c:{pid:04x})");
        if !vendor.to_ascii_uppercase().contains("SONY") {
            return Err("USB Mass Storage device did not identify as a Sony camera".into());
        }
        println!("Switching camera to USB service mode...");
        senser_start(&mut tr);
        let _ = senser_authenticate(&mut tr);
        drop(tr);

        let deadline = Instant::now() + Duration::from_secs(6);
        while Instant::now() < deadline {
            std::thread::sleep(Duration::from_millis(400));
            if let Ok((_m, mut s)) = find_sony_devices(&ctx) {
                if s.len() == 1 {
                    let (sdev, spid) = s.pop().unwrap();
                    println!("Camera switched to service mode (054c:{spid:04x})");
                    return RusbTransport::open_device(sdev, spid, false);
                }
            }
        }
        return Err(
            "camera did not re-enumerate in USB service mode within 6 seconds (on Windows, install libusb-win32 for 054C:0336 via Zadig and run again)."
                .into(),
        );
    }

    let (sdev, spid) = senser.pop().unwrap();
    println!("Found camera already in service mode (054c:{spid:04x})");
    RusbTransport::open_device(sdev, spid, false)
}
