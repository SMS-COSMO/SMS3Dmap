#import "MacBridge.h"

#import <Cocoa/Cocoa.h>
#import <CoreLocation/CoreLocation.h>

static __weak NSView *gRootView;
static NSString *gClipboardText = @"";
static NSString *gImportedText = @"";
static NSInteger gImportState = 0;
static CLLocation *gLatestLocation;
static CLLocationManager *gLocationManager;
static NSSharingServicePicker *gSharingPicker;

@interface SMSMacLocationDelegate : NSObject <CLLocationManagerDelegate>
@end

@implementation SMSMacLocationDelegate

- (void)locationManager:(CLLocationManager *)manager didUpdateLocations:(NSArray<CLLocation *> *)locations {
    CLLocation *location = locations.lastObject;
    if (location && location.horizontalAccuracy >= 0) gLatestLocation = location;
}

@end

static SMSMacLocationDelegate *gLocationDelegate;

extern "C" {

bool SMS3DCopyTextToClipboard(const char *utf8Text) {
    NSString *text = utf8Text ? [NSString stringWithUTF8String:utf8Text] : nil;
    if (!text) return false;
    NSPasteboard *pasteboard = NSPasteboard.generalPasteboard;
    [pasteboard clearContents];
    return [pasteboard writeObjects:@[text]];
}

const char *SMS3DGetTextFromClipboard(void) {
    gClipboardText = [[NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString] copy] ?: @"";
    return gClipboardText.UTF8String;
}

bool SMS3DOpenExternalURL(const char *utf8URL) {
    NSString *string = utf8URL ? [NSString stringWithUTF8String:utf8URL] : nil;
    NSURL *url = string ? [NSURL URLWithString:string] : nil;
    return url && [NSWorkspace.sharedWorkspace openURL:url];
}

bool SMS3DShareFile(const char *utf8Path) {
    NSString *path = utf8Path ? [NSString stringWithUTF8String:utf8Path] : nil;
    if (!path || !gRootView || ![NSFileManager.defaultManager fileExistsAtPath:path]) return false;
    NSURL *url = [NSURL fileURLWithPath:path];
    gSharingPicker = [[NSSharingServicePicker alloc] initWithItems:@[url]];
    NSRect rect = NSMakeRect(NSWidth(gRootView.bounds) / 2, NSHeight(gRootView.bounds) / 2, 1, 1);
    [gSharingPicker showRelativeToRect:rect ofView:gRootView preferredEdge:NSMinYEdge];
    return true;
}

void SMS3DPickTextFiles(void) {
    if (gImportState == 1) return;
    gImportedText = @"";
    gImportState = 1;
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    panel.allowsMultipleSelection = YES;
    panel.allowedFileTypes = @[@"txt"];
    if ([panel runModal] != NSModalResponseOK) {
        gImportState = 3;
        return;
    }
    NSMutableString *combined = [NSMutableString string];
    const NSStringEncoding gb18030 = CFStringConvertEncodingToNSStringEncoding(kCFStringEncodingGB_18030_2000);
    for (NSURL *url in panel.URLs) {
        NSData *data = [NSData dataWithContentsOfURL:url];
        if (!data) continue;
        NSString *text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        if (!text) text = [[NSString alloc] initWithData:data encoding:gb18030];
        if (!text) continue;
        if (combined.length) [combined appendString:@"\n"];
        [combined appendString:text];
    }
    gImportedText = [combined copy];
    gImportState = combined.length ? 2 : 3;
}

int SMS3DImportState(void) {
    return (int)gImportState;
}

const char *SMS3DImportedText(void) {
    return gImportedText.UTF8String;
}

void SMS3DStartLocationUpdates(void) {
    if (![NSThread isMainThread]) {
        dispatch_async(dispatch_get_main_queue(), ^{ SMS3DStartLocationUpdates(); });
        return;
    }
    if (!gLocationManager) {
        gLocationManager = [[CLLocationManager alloc] init];
        gLocationDelegate = [[SMSMacLocationDelegate alloc] init];
        gLocationManager.delegate = gLocationDelegate;
        gLocationManager.desiredAccuracy = kCLLocationAccuracyBest;
    }
    if ([CLLocationManager authorizationStatus] == kCLAuthorizationStatusNotDetermined) {
        [gLocationManager requestWhenInUseAuthorization];
    }
    [gLocationManager startUpdatingLocation];
}

bool SMS3DLocationReady(void) {
    return gLatestLocation && fabs(gLatestLocation.timestamp.timeIntervalSinceNow) < 30.0;
}

double SMS3DLocationLatitude(void) {
    return gLatestLocation ? gLatestLocation.coordinate.latitude : 0.0;
}

double SMS3DLocationLongitude(void) {
    return gLatestLocation ? gLatestLocation.coordinate.longitude : 0.0;
}

double SMS3DLocationAccuracy(void) {
    return gLatestLocation ? gLatestLocation.horizontalAccuracy : 1e9;
}

void SMS3DSetRootViewController(void *view) {
    gRootView = (__bridge NSView *)view;
}

} // extern "C"
