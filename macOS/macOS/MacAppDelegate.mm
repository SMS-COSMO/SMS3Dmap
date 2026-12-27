#import "MacAppDelegate.h"
#import "MacOpenGLView.h"
#import "MacBridge.h"

@interface MacAppDelegate ()
@property(nonatomic, strong) NSWindow *window;
@property(nonatomic, strong) MacOpenGLView *openGLView;
@end

@implementation MacAppDelegate

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    [NSApplication.sharedApplication setActivationPolicy:NSApplicationActivationPolicyRegular];
    const NSRect frame = NSMakeRect(0, 0, 1280, 800);
    const NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
        NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    self.window = [[NSWindow alloc] initWithContentRect:frame styleMask:style backing:NSBackingStoreBuffered defer:NO];
    self.window.title = @"深中3D导航地图";
    self.window.delegate = self;
    self.window.acceptsMouseMovedEvents = YES;
    self.openGLView = [[MacOpenGLView alloc] initWithFrame:frame];
    self.window.contentView = self.openGLView;
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [self.window makeFirstResponder:self.openGLView];
    [NSApplication.sharedApplication activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return YES;
}

- (void)applicationWillTerminate:(NSNotification *)notification {
    SMS3DStop();
}

- (void)windowDidBecomeKey:(NSNotification *)notification {
    SMS3DSetActive(true);
}

- (void)windowDidResignKey:(NSNotification *)notification {
    SMS3DMacReleaseKeys();
    SMS3DSetActive(false);
}

@end
