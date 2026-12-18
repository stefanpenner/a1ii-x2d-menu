use crate::senser::{senser_authenticate, senser_start, Transport, SENSER_PIDS, SONY_VID};
use rusb::{Context, DeviceHandle, Direction, TransferType, UsbContext};
use std::time::{Duration, Instant};

const USB_CLASS_MSC: u8 = 0x08;
const USB_CLASS_PTP: u8 = 0x06;
const USB_CLASS_VENDOR: u8 = 0xFF;
const IO_TIMEOUT: Duration = Duration::from_secs(5);

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SonyUsbMode {
    MassStorage,
    Service,
    Other(u8),
}

impl SonyUsbMode {
    pub fn short_label(self) -> &'static str {
        match self {
            SonyUsbMode::MassStorage => "MSC",
            SonyUsbMode::Service => "Service",
            SonyUsbMode::Other(USB_CLASS_PTP) => "MTP / PC Remote",
            SonyUsbMode::Other(_) => "Other USB mode",
        }
    }

    pub fn long_label(self) -> &'static str {
        match self {
            SonyUsbMode::MassStorage => "Mass Storage (MSC)",
            SonyUsbMode::Service => "Service Mode",
            SonyUsbMode::Other(USB_CLASS_PTP) => "MTP / PC Remote (switch to Mass Storage)",
            SonyUsbMode::Other(_) => "Unsupported USB Mode (switch to Mass Storage)",
        }
    }
}

#[derive(Clone, Debug)]
pub struct SonyUsbInfo {
    pub pid: u16,
    pub is_service: bool,
    pub mode: SonyUsbMode,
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
                if cfg!(target_os = "macos") {
                    std::thread::sleep(Duration::from_millis(60));
                }
            }
        }

        let mut claim_res = handle.claim_interface(0);

        #[cfg(target_os = "macos")]
        if claim_res.is_err() {
            if detach_kernel {
                // On macOS 15+, a prior run may have left IOUSBHostInterface@0 with no child
                // kernel driver (so kernel_driver_active(0) is false), OR USBDeviceReEnumerate
                // with kUSBReEnumerateCaptureDeviceMask needs to run for this process before
                // USBInterfaceOpen succeeds. Try unconditional capture, then active config reset.
                let _ = handle.detach_kernel_driver(0);
                std::thread::sleep(Duration::from_millis(150));
                claim_res = handle.claim_interface(0);
                if claim_res.is_err() {
                    let _ = handle.set_active_configuration(1);
                    std::thread::sleep(Duration::from_millis(120));
                    claim_res = handle.claim_interface(0);
                }
            } else {
                // Service mode (054c:0336) right after USB re-enumeration can need a short settle.
                for _ in 0..3 {
                    std::thread::sleep(Duration::from_millis(150));
                    claim_res = handle.claim_interface(0);
                    if claim_res.is_ok() {
                        break;
                    }
                }
            }
        }

        claim_res.map_err(|e| {
            if cfg!(target_os = "macos") {
                format!(
                    "could not claim USB interface 0 ({e}). Unplug the USB cable, turn the camera off and on, close Finder/Photos, and reconnect in USB Mass Storage mode."
                )
            } else {
                format!("could not claim USB interface 0 ({e})")
            }
        })?;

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

#[derive(Clone, Debug, PartialEq, Eq)]
struct MacOsIoregSony {
    pid: u16,
    product: String,
    iface_classes: Vec<u8>,
    disks: Vec<String>,
}

fn parse_ioreg_u64(line: &str, key: &str) -> Option<u64> {
    let idx = line.find(key)?;
    let rest = line[idx + key.len()..].trim();
    let rest = rest.strip_prefix('=')?.trim();
    let num: String = rest.chars().take_while(|c| c.is_ascii_digit()).collect();
    if num.is_empty() {
        None
    } else {
        num.parse::<u64>().ok()
    }
}

fn parse_ioreg_string(line: &str, key: &str) -> Option<String> {
    let idx = line.find(key)?;
    let rest = line[idx + key.len()..].trim();
    let rest = rest.strip_prefix('=')?.trim();
    let rest = rest.strip_prefix('"')?;
    let end = rest.find('"')?;
    Some(rest[..end].to_string())
}

fn parse_macos_ioreg_sony(text: &str) -> Vec<MacOsIoregSony> {
    #[derive(Clone, Copy, PartialEq, Eq)]
    enum NodeKind {
        Device,
        Interface,
        Media,
        Other,
    }

    struct Pending {
        indent: usize,
        vid: Option<u16>,
        pid: Option<u16>,
        product: Option<String>,
        iface_classes: Vec<u8>,
        disks: Vec<String>,
        node: NodeKind,
        media_whole: bool,
        media_bsd: Option<String>,
    }

    impl Pending {
        fn flush_media(&mut self) {
            if self.node == NodeKind::Media && self.media_whole {
                if let Some(d) = self.media_bsd.take() {
                    if d.starts_with("disk") && !self.disks.contains(&d) {
                        self.disks.push(d);
                    }
                }
            }
            self.media_whole = false;
            self.media_bsd = None;
        }

        fn into_sony(mut self) -> Option<MacOsIoregSony> {
            self.flush_media();
            if self.vid != Some(SONY_VID) {
                return None;
            }
            let pid = self.pid?;
            Some(MacOsIoregSony {
                pid,
                product: self
                    .product
                    .unwrap_or_else(|| format!("Sony USB (054c:{pid:04x})")),
                iface_classes: self.iface_classes,
                disks: self.disks,
            })
        }
    }

    let mut out = Vec::new();
    let mut stack: Vec<Pending> = Vec::new();

    for line in text.lines() {
        if let Some(indent) = line.find("+-o ") {
            // Pop any active IOUSBHostDevice entries whose subtree has ended
            while let Some(top) = stack.last() {
                if indent <= top.indent {
                    if let Some(done) = stack.pop().and_then(Pending::into_sony) {
                        out.push(done);
                    }
                } else {
                    break;
                }
            }

            if line.contains("<class IOUSBHostDevice,") {
                stack.push(Pending {
                    indent,
                    vid: None,
                    pid: None,
                    product: None,
                    iface_classes: Vec::new(),
                    disks: Vec::new(),
                    node: NodeKind::Device,
                    media_whole: false,
                    media_bsd: None,
                });
                continue;
            }

            if let Some(cur) = stack.last_mut() {
                cur.flush_media();
                cur.node = if line.contains("<class IOUSBHostInterface,") {
                    NodeKind::Interface
                } else if line.contains("<class IOMedia,") {
                    NodeKind::Media
                } else {
                    NodeKind::Other
                };
            }
            continue;
        }

        let Some(cur) = stack.last_mut() else {
            continue;
        };

        match cur.node {
            NodeKind::Device => {
                if cur.vid.is_none() {
                    if let Some(v) = parse_ioreg_u64(line, "\"idVendor\"") {
                        cur.vid = Some(v as u16);
                    }
                }
                if cur.pid.is_none() {
                    if let Some(p) = parse_ioreg_u64(line, "\"idProduct\"") {
                        cur.pid = Some(p as u16);
                    }
                }
                if cur.product.is_none() {
                    if let Some(name) = parse_ioreg_string(line, "\"USB Product Name\"")
                        .or_else(|| parse_ioreg_string(line, "\"kUSBProductString\""))
                    {
                        cur.product = Some(name);
                    }
                }
            }
            NodeKind::Interface => {
                if let Some(cls) = parse_ioreg_u64(line, "\"bInterfaceClass\"") {
                    cur.iface_classes.push(cls as u8);
                }
            }
            NodeKind::Media => {
                if line.contains("\"Whole\" = Yes") {
                    cur.media_whole = true;
                }
                if let Some(bsd) = parse_ioreg_string(line, "\"BSD Name\"") {
                    cur.media_bsd = Some(bsd);
                }
            }
            NodeKind::Other => {}
        }
    }

    while let Some(top) = stack.pop() {
        if let Some(done) = top.into_sony() {
            out.push(done);
        }
    }

    out
}

#[cfg(target_os = "macos")]
fn query_macos_ioreg_sony() -> Result<Vec<MacOsIoregSony>, String> {
    use std::process::Command;
    let out = Command::new("ioreg")
        .args(["-r", "-c", "IOUSBHostDevice", "-l", "-w", "0"])
        .output()
        .map_err(|e| format!("failed to run ioreg: {e}"))?;
    let text = String::from_utf8_lossy(&out.stdout);
    Ok(parse_macos_ioreg_sony(&text))
}

#[cfg(target_os = "macos")]
fn is_root_euid_macos() -> bool {
    extern "C" {
        fn geteuid() -> u32;
    }
    unsafe { geteuid() == 0 }
}

#[cfg(target_os = "macos")]
pub fn list_sony_devices() -> Result<Vec<SonyUsbInfo>, String> {
    // On macOS 15+, IOUSBHostDevice marks Mass Storage devices with
    // `NeedsDeviceAccessEntitlement = Yes`, so non-root libusb enumeration fails
    // with kIOReturnNoResources and spams AppleUSBHostUserClient kernel logs.
    // Querying the I/O Registry works without root, takes ~30 ms, and detects
    // MSC, Service Mode, and wrong USB modes (MTP / PC Remote).
    let raw = query_macos_ioreg_sony()?;
    let mut out = Vec::new();
    for d in raw {
        let mode = if d.iface_classes.contains(&USB_CLASS_VENDOR) && SENSER_PIDS.contains(&d.pid) {
            SonyUsbMode::Service
        } else if d.iface_classes.contains(&USB_CLASS_MSC) {
            SonyUsbMode::MassStorage
        } else {
            SonyUsbMode::Other(d.iface_classes.first().copied().unwrap_or(0))
        };
        out.push(SonyUsbInfo {
            pid: d.pid,
            is_service: mode == SonyUsbMode::Service,
            mode,
            product: d.product,
        });
    }
    Ok(out)
}

#[cfg(not(target_os = "macos"))]
pub fn list_sony_devices() -> Result<Vec<SonyUsbInfo>, String> {
    let ctx = Context::new().map_err(|e| format!("libusb init failed: {e}"))?;
    let list = ctx
        .devices()
        .map_err(|e| format!("failed to enumerate USB devices: {e}"))?;
    let mut out = Vec::new();
    for dev in list.iter() {
        let Ok(desc) = dev.device_descriptor() else { continue };
        if desc.vendor_id() != SONY_VID {
            continue;
        }
        let pid = desc.product_id();
        let iface0_class = dev
            .active_config_descriptor()
            .ok()
            .and_then(|cfg| {
                cfg.interfaces()
                    .next()
                    .and_then(|i| i.descriptors().next())
                    .map(|d| d.class_code())
            })
            .unwrap_or(0);
        let mode = if iface0_class == USB_CLASS_VENDOR && SENSER_PIDS.contains(&pid) {
            SonyUsbMode::Service
        } else if iface0_class == USB_CLASS_MSC {
            SonyUsbMode::MassStorage
        } else {
            SonyUsbMode::Other(iface0_class)
        };
        let default_name = match mode {
            SonyUsbMode::MassStorage => "Sony Mass Storage",
            SonyUsbMode::Service => "Sony Service Mode",
            SonyUsbMode::Other(_) => "Sony USB Camera",
        };
        let product = dev
            .open()
            .ok()
            .and_then(|h| h.read_product_string_ascii(&desc).ok())
            .unwrap_or_else(|| default_name.into());
        out.push(SonyUsbInfo {
            pid,
            is_service: mode == SonyUsbMode::Service,
            mode,
            product,
        });
    }
    Ok(out)
}

#[cfg(target_os = "macos")]
fn unmount_macos_sony_disks() -> Result<(), String> {
    use std::process::Command;

    if !is_root_euid_macos() {
        return Err(
            "macOS holds the camera with its Mass Storage driver. Re-run with `sudo voidsony ...`."
                .into(),
        );
    }

    let sony = query_macos_ioreg_sony()?;
    let mut disks = Vec::new();
    for d in sony {
        for disk in d.disks {
            if !disks.contains(&disk) {
                disks.push(disk);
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
    #[cfg(target_os = "macos")]
    if !is_root_euid_macos() {
        return Err(
            "macOS requires administrator privileges to access the Sony camera over USB. Re-run with `sudo voidsony ...`."
                .into(),
        );
    }

    let ctx = Context::new().map_err(|e| format!("libusb init failed: {e}"))?;
    let (mut msc, mut senser) = find_sony_devices(&ctx)?;
    if msc.len() + senser.len() != 1 {
        if msc.is_empty() && senser.is_empty() {
            if let Ok(all) = list_sony_devices() {
                if let Some(other) = all.iter().find(|d| matches!(d.mode, SonyUsbMode::Other(_))) {
                    return Err(format!(
                        "{} (054c:{:04x}) is connected in {} — on the camera set MENU -> Setup -> USB -> USB Connection Mode -> Mass Storage (MSC).",
                        other.product,
                        other.pid,
                        other.mode.short_label()
                    ));
                }
            }
        }
        return Err(format!(
            "found {} Sony Mass Storage and {} Sony service device(s); connect one supported Sony camera in USB Mass Storage (MSC) mode.",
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

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_sony_behind_hub_and_media_disks() {
        let sample = r#"
+-o TS5 Plus USB 3 Hub@00200000  <class IOUSBHostDevice, id 0x1>
  | {
  |   "idVendor" = 8584
  |   "idProduct" = 8309
  |   "USB Product Name" = "TS5 Plus Hub"
  | }
  | +-o ILCE-1M2@00210000  <class IOUSBHostDevice, id 0x2>
  |   | {
  |   |   "idProduct" = 3818
  |   |   "USB Product Name" = "ILCE-1M2"
  |   |   "idVendor" = 1356
  |   | }
  |   +-o IOUSBHostInterface@0  <class IOUSBHostInterface, id 0x3>
  |     | {
  |     |   "bInterfaceClass" = 8
  |     | }
  |     +-o IOUSBMassStorageInterfaceNub  <class IOUSBMassStorageInterfaceNub, id 0x4>
  |       +-o SONY DSC Media  <class IOMedia, id 0x5>
  |         | {
  |         |   "BSD Name" = "disk20"
  |         |   "Whole" = Yes
  |         | }
  |         +-o Untitled 1  <class IOMedia, id 0x6>
  |           | {
  |           |   "BSD Name" = "disk20s1"
  |           |   "Whole" = No
  |           | }
  | +-o ILCE-7RM5@00220000  <class IOUSBHostDevice, id 0x7>
  |   | {
  |   |   "idVendor" = 1356
  |   |   "idProduct" = 3599
  |   |   "USB Product Name" = "ILCE-7RM5"
  |   | }
  |   +-o IOUSBHostInterface@0  <class IOUSBHostInterface, id 0x8>
  |     | {
  |     |   "bInterfaceClass" = 6
  |     | }
"#;
        let devs = parse_macos_ioreg_sony(sample);
        assert_eq!(devs.len(), 2);
        assert_eq!(devs[0].pid, 0x0EEA);
        assert_eq!(devs[0].product, "ILCE-1M2");
        assert_eq!(devs[0].iface_classes, vec![8]);
        assert_eq!(devs[0].disks, vec!["disk20".to_string()]);

        assert_eq!(devs[1].pid, 3599);
        assert_eq!(devs[1].product, "ILCE-7RM5");
        assert_eq!(devs[1].iface_classes, vec![6]);
        assert!(devs[1].disks.is_empty());
    }
}
