#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>

#define CAM_W 640
#define CAM_H 480

static pthread_mutex_t g_cam_mu = PTHREAD_MUTEX_INITIALIZER;
static uint8_t g_cam_buf[CAM_W * CAM_H * 4];
static int g_cam_has_new = 0;
static int g_cam_state = 0; /* 0=off, 1=starting, 2=streaming, -1=denied/unavailable */

@interface VoidSonyCamDelegate : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
@end

@implementation VoidSonyCamDelegate
- (void)captureOutput:(AVCaptureOutput *)output
didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
       fromConnection:(AVCaptureConnection *)connection
{
    (void)output;
    (void)connection;
    CVImageBufferRef img = CMSampleBufferGetImageBuffer(sampleBuffer);
    if (!img) return;
    CVPixelBufferLockBaseAddress(img, kCVPixelBufferLock_ReadOnly);
    const uint8_t *base = (const uint8_t *)CVPixelBufferGetBaseAddress(img);
    size_t sw = CVPixelBufferGetWidth(img);
    size_t sh = CVPixelBufferGetHeight(img);
    size_t stride = CVPixelBufferGetBytesPerRow(img);
    if (base && sw > 0 && sh > 0) {
        /* Center-crop to 4:3 and nearest-scale into 640x480 RGBA */
        size_t crop_w = sw;
        size_t crop_h = sh;
        if (sw * CAM_H > sh * CAM_W) {
            crop_w = (sh * CAM_W) / CAM_H;
        } else {
            crop_h = (sw * CAM_H) / CAM_W;
        }
        size_t x0 = (sw - crop_w) / 2;
        size_t y0 = (sh - crop_h) / 2;

        pthread_mutex_lock(&g_cam_mu);
        for (int y = 0; y < CAM_H; y++) {
            size_t sy = y0 + ((size_t)y * crop_h) / CAM_H;
            const uint8_t *row = base + sy * stride;
            uint8_t *dst = g_cam_buf + (size_t)y * CAM_W * 4;
            for (int x = 0; x < CAM_W; x++) {
                size_t sx = x0 + ((size_t)x * crop_w) / CAM_W;
                const uint8_t *p = row + sx * 4;
                /* BGRA -> RGBA */
                dst[x * 4 + 0] = p[2];
                dst[x * 4 + 1] = p[1];
                dst[x * 4 + 2] = p[0];
                dst[x * 4 + 3] = 255;
            }
        }
        g_cam_has_new = 1;
        g_cam_state = 2;
        pthread_mutex_unlock(&g_cam_mu);
    }
    CVPixelBufferUnlockBaseAddress(img, kCVPixelBufferLock_ReadOnly);
}
@end

static AVCaptureSession *g_session = nil;
static VoidSonyCamDelegate *g_delegate = nil;
static dispatch_queue_t g_cam_queue = nil;

static void start_session_internal(void)
{
    @autoreleasepool {
        AVCaptureDevice *dev = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
        if (!dev) {
            pthread_mutex_lock(&g_cam_mu);
            g_cam_state = -1;
            pthread_mutex_unlock(&g_cam_mu);
            return;
        }
        NSError *err = nil;
        AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice:dev error:&err];
        if (!input || err) {
            pthread_mutex_lock(&g_cam_mu);
            g_cam_state = -1;
            pthread_mutex_unlock(&g_cam_mu);
            return;
        }
        AVCaptureSession *sess = [[AVCaptureSession alloc] init];
        if ([sess canSetSessionPreset:AVCaptureSessionPreset640x480]) {
            sess.sessionPreset = AVCaptureSessionPreset640x480;
        } else if ([sess canSetSessionPreset:AVCaptureSessionPresetMedium]) {
            sess.sessionPreset = AVCaptureSessionPresetMedium;
        }
        if ([sess canAddInput:input]) {
            [sess addInput:input];
        }
        AVCaptureVideoDataOutput *output = [[AVCaptureVideoDataOutput alloc] init];
        output.videoSettings = @{
            (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA)
        };
        output.alwaysDiscardsLateVideoFrames = YES;
        if (!g_delegate) g_delegate = [[VoidSonyCamDelegate alloc] init];
        if (!g_cam_queue) g_cam_queue = dispatch_queue_create("com.stefanpenner.voidsony.webcam", DISPATCH_QUEUE_SERIAL);
        [output setSampleBufferDelegate:g_delegate queue:g_cam_queue];
        if ([sess canAddOutput:output]) {
            [sess addOutput:output];
        }
        g_session = sess;
        dispatch_async(g_cam_queue, ^{
            [sess startRunning];
        });
    }
}

int mac_webcam_start(void)
{
    if (g_session) return 1;
    pthread_mutex_lock(&g_cam_mu);
    g_cam_state = 1;
    g_cam_has_new = 0;
    pthread_mutex_unlock(&g_cam_mu);

    AVAuthorizationStatus st = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
    if (st == AVAuthorizationStatusAuthorized) {
        start_session_internal();
        return 1;
    } else if (st == AVAuthorizationStatusNotDetermined) {
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL granted) {
            if (granted) {
                start_session_internal();
            } else {
                pthread_mutex_lock(&g_cam_mu);
                g_cam_state = -1;
                pthread_mutex_unlock(&g_cam_mu);
            }
        }];
        return 1;
    } else {
        pthread_mutex_lock(&g_cam_mu);
        g_cam_state = -1;
        pthread_mutex_unlock(&g_cam_mu);
        return 0;
    }
}

void mac_webcam_stop(void)
{
    AVCaptureSession *sess = g_session;
    g_session = nil;
    if (sess && g_cam_queue) {
        dispatch_async(g_cam_queue, ^{
            [sess stopRunning];
        });
    }
    pthread_mutex_lock(&g_cam_mu);
    g_cam_state = 0;
    g_cam_has_new = 0;
    pthread_mutex_unlock(&g_cam_mu);
}

int mac_webcam_state(void)
{
    pthread_mutex_lock(&g_cam_mu);
    int s = g_cam_state;
    pthread_mutex_unlock(&g_cam_mu);
    return s;
}

int mac_webcam_poll_rgba(uint8_t *dst_rgba)
{
    pthread_mutex_lock(&g_cam_mu);
    int has = g_cam_has_new;
    if (has && dst_rgba) {
        memcpy(dst_rgba, g_cam_buf, sizeof(g_cam_buf));
        g_cam_has_new = 0;
    }
    pthread_mutex_unlock(&g_cam_mu);
    return has;
}
