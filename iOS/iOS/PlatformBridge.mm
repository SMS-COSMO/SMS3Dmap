#import "SMS3DBridge.h"

#import <CoreLocation/CoreLocation.h>
#import <UIKit/UIKit.h>

static __weak UIViewController *gRootViewController;
static NSString *gClipboardText = @"";
static NSString *gImportedText = @"";
static NSInteger gImportState = 0;
static CLLocation *gLatestLocation;
static CLLocationManager *gLocationManager;

static UIViewController *SMSTopViewController(void) {
    UIViewController *controller = gRootViewController;
    while (controller.presentedViewController) controller = controller.presentedViewController;
    return controller;
}

@interface SMSLocationDelegate : NSObject <CLLocationManagerDelegate>
@end

@implementation SMSLocationDelegate

- (void)locationManager:(CLLocationManager *)manager didUpdateLocations:(NSArray<CLLocation *> *)locations {
    CLLocation *location = locations.lastObject;
    if (location && location.horizontalAccuracy >= 0) gLatestLocation = location;
}

@end

static SMSLocationDelegate *gLocationDelegate;

@interface SMSDocumentPickerDelegate : NSObject <UIDocumentPickerDelegate>
@end

@implementation SMSDocumentPickerDelegate

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSMutableString *combined = [NSMutableString string];
    const NSStringEncoding gb18030 = CFStringConvertEncodingToNSStringEncoding(kCFStringEncodingGB_18030_2000);
    for (NSURL *url in urls) {
        const BOOL accessing = [url startAccessingSecurityScopedResource];
        NSData *data = [NSData dataWithContentsOfURL:url];
        if (accessing) [url stopAccessingSecurityScopedResource];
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

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller {
    gImportState = 3;
}

@end

static SMSDocumentPickerDelegate *gDocumentPickerDelegate;

extern "C" {

bool SMS3DCopyTextToClipboard(const char *utf8Text) {
    NSString *text = utf8Text ? [NSString stringWithUTF8String:utf8Text] : nil;
    if (!text) return false;
    UIPasteboard.generalPasteboard.string = text;
    return true;
}

const char *SMS3DGetTextFromClipboard(void) {
    gClipboardText = [UIPasteboard.generalPasteboard.string copy] ?: @"";
    return gClipboardText.UTF8String;
}

bool SMS3DOpenExternalURL(const char *utf8URL) {
    NSString *string = utf8URL ? [NSString stringWithUTF8String:utf8URL] : nil;
    NSURL *url = string ? [NSURL URLWithString:string] : nil;
    if (!url || ![UIApplication.sharedApplication canOpenURL:url]) return false;
    [UIApplication.sharedApplication openURL:url options:@{} completionHandler:nil];
    return true;
}

bool SMS3DShareFile(const char *utf8Path) {
    NSString *path = utf8Path ? [NSString stringWithUTF8String:utf8Path] : nil;
    if (!path || ![NSFileManager.defaultManager fileExistsAtPath:path]) return false;
    UIViewController *presenter = SMSTopViewController();
    if (!presenter) return false;
    UIActivityViewController *activity = [[UIActivityViewController alloc] initWithActivityItems:@[[NSURL fileURLWithPath:path]] applicationActivities:nil];
    UIPopoverPresentationController *popover = activity.popoverPresentationController;
    if (popover) {
        popover.sourceView = presenter.view;
        popover.sourceRect = CGRectMake(CGRectGetMidX(presenter.view.bounds), CGRectGetMidY(presenter.view.bounds), 0, 0);
        popover.permittedArrowDirections = 0;
    }
    [presenter presentViewController:activity animated:YES completion:nil];
    return true;
}

void SMS3DPickTextFiles(void) {
    UIViewController *presenter = SMSTopViewController();
    if (!presenter || gImportState == 1) return;
    gImportedText = @"";
    gImportState = 1;
    if (!gDocumentPickerDelegate) gDocumentPickerDelegate = [[SMSDocumentPickerDelegate alloc] init];
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc] initWithDocumentTypes:@[@"public.plain-text", @"public.text"] inMode:UIDocumentPickerModeImport];
    picker.delegate = gDocumentPickerDelegate;
    picker.allowsMultipleSelection = YES;
    [presenter presentViewController:picker animated:YES completion:nil];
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
        gLocationDelegate = [[SMSLocationDelegate alloc] init];
        gLocationManager.delegate = gLocationDelegate;
        gLocationManager.desiredAccuracy = kCLLocationAccuracyBest;
        gLocationManager.pausesLocationUpdatesAutomatically = YES;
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

void SMS3DSetRootViewController(void *viewController) {
    gRootViewController = (__bridge UIViewController *)viewController;
}

} // extern "C"
