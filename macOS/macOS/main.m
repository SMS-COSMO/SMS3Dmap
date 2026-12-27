#import <Cocoa/Cocoa.h>
#import "MacAppDelegate.h"

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSApplication *application = NSApplication.sharedApplication;
        MacAppDelegate *delegate = [[MacAppDelegate alloc] init];
        application.delegate = delegate;
        [application run];
    }
    return 0;
}
