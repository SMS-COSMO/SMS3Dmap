#import "MacOpenGLView.h"
#import "MacBridge.h"

@interface MacOpenGLView () <NSTextFieldDelegate>
@property(nonatomic, strong) NSTimer *frameTimer;
@property(nonatomic, strong) NSTextField *textField;
@property(nonatomic, strong) NSTrackingArea *trackingArea;
@property(nonatomic, assign) uint32_t lastTextRevision;
@property(nonatomic, assign) uint32_t lastKeyboardRequest;
@property(nonatomic, assign) BOOL synchronizingText;
@property(nonatomic, assign) BOOL engineStarted;
@property(nonatomic, assign) BOOL engineFailed;
@end

@implementation MacOpenGLView

- (instancetype)initWithFrame:(NSRect)frameRect {
    const NSOpenGLPixelFormatAttribute attributes[] = {
        NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion3_2Core,
        NSOpenGLPFAColorSize, 24,
        NSOpenGLPFAAlphaSize, 8,
        NSOpenGLPFADepthSize, 24,
        NSOpenGLPFAStencilSize, 8,
        NSOpenGLPFADoubleBuffer,
        NSOpenGLPFAAccelerated,
        0
    };
    NSOpenGLPixelFormat *format = [[NSOpenGLPixelFormat alloc] initWithAttributes:attributes];
    self = [super initWithFrame:frameRect pixelFormat:format];
    if (self) {
        self.wantsBestResolutionOpenGLSurface = YES;
        self.lastTextRevision = UINT32_MAX;
        [self configureTextField];
    }
    return self;
}

- (void)dealloc {
    [self.frameTimer invalidate];
    SMS3DSetRootViewController(nullptr);
}

- (void)prepareOpenGL {
    [super prepareOpenGL];
    [self.openGLContext makeCurrentContext];
    GLint interval = 1;
    [self.openGLContext setValues:&interval forParameter:NSOpenGLContextParameterSwapInterval];
}

- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    if (!self.window) return;
    SMS3DSetRootViewController((__bridge void *)self);
    if (!self.frameTimer) {
        self.frameTimer = [NSTimer scheduledTimerWithTimeInterval:1.0 / 60.0 repeats:YES block:^(NSTimer *timer) {
            [self synchronizeTextInput];
            if (SMS3DImportState() != 1) self.needsDisplay = YES;
        }];
    }
    [self.window makeFirstResponder:self];
}

- (void)reshape {
    [super reshape];
    [self.openGLContext update];
    if (self.engineStarted) {
        NSRect backing = [self convertRectToBacking:self.bounds];
        SMS3DResize((int)backing.size.width, (int)backing.size.height);
    }
}

- (void)startEngineIfNeeded {
    if (self.engineStarted || self.engineFailed || !self.window) return;
    NSRect backing = [self convertRectToBacking:self.bounds];
    if (backing.size.width <= 0 || backing.size.height <= 0) return;
    [self.openGLContext makeCurrentContext];

    NSURL *support = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
    NSString *bundleID = NSBundle.mainBundle.bundleIdentifier ?: @"com.shenzhen.sms3dmap.macos";
    NSURL *dataDirectory = [support URLByAppendingPathComponent:bundleID isDirectory:YES];
    [NSFileManager.defaultManager createDirectoryAtURL:dataDirectory withIntermediateDirectories:YES attributes:nil error:nil];
    NSString *resources = [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"Resources"];
    SMS3DSetPaths(resources.UTF8String, dataDirectory.path.UTF8String);
    if (!SMS3DStart((int)backing.size.width, (int)backing.size.height)) {
        self.engineFailed = YES;
        NSAlert *alert = [[NSAlert alloc] init];
        alert.alertStyle = NSAlertStyleCritical;
        alert.messageText = @"地图初始化失败";
        alert.informativeText = [NSString stringWithUTF8String:SMS3DLastError()];
        [alert runModal];
        return;
    }
    self.engineStarted = YES;
}

- (void)drawRect:(NSRect)dirtyRect {
    [self startEngineIfNeeded];
    if (!self.engineStarted) return;
    [self.openGLContext makeCurrentContext];
    SMS3DRender();
    [self.openGLContext flushBuffer];
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (void)configureTextField {
    self.textField = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 1, 1)];
    self.textField.delegate = self;
    self.textField.alphaValue = 0.01;
    self.textField.textColor = NSColor.clearColor;
    self.textField.backgroundColor = NSColor.clearColor;
    self.textField.bordered = NO;
    self.textField.focusRingType = NSFocusRingTypeNone;
    [self addSubview:self.textField];
}

- (void)synchronizeTextInput {
    if (!self.engineStarted) return;
    const uint32_t revision = SMS3DTextInputRevision();
    const uint32_t request = SMS3DTextInputKeyboardRequest();
    if (revision != self.lastTextRevision) {
        self.lastTextRevision = revision;
        [self copyTextFromEngine];
    }
    if (request != self.lastKeyboardRequest) {
        self.lastKeyboardRequest = request;
        if (SMS3DTextInputActive()) {
            [self copyTextFromEngine];
            [self.window makeFirstResponder:self.textField];
            [self.textField.currentEditor selectAll:nil];
            if (self.textField.currentEditor) {
                NSText *editor = self.textField.currentEditor;
                editor.selectedRange = NSMakeRange(editor.string.length, 0);
            }
        }
    }
    if (!SMS3DTextInputActive() && self.window.firstResponder == self.textField.currentEditor) {
        [self.window makeFirstResponder:self];
    }
}

- (void)copyTextFromEngine {
    NSString *text = [NSString stringWithUTF8String:SMS3DTextInputText()] ?: @"";
    if (![self.textField.stringValue isEqualToString:text]) {
        self.synchronizingText = YES;
        self.textField.stringValue = text;
        self.synchronizingText = NO;
    }
}

- (void)pushTextToEngine {
    if (self.synchronizingText || !SMS3DTextInputActive()) return;
    NSString *text = self.textField.stringValue ?: @"";
    NSUInteger cursor = text.length;
    if (self.textField.currentEditor) cursor = self.textField.currentEditor.selectedRange.location;
    NSString *prefix = [text substringToIndex:MIN(cursor, text.length)];
    SMS3DTextInputUpdate(text.UTF8String, (int)[prefix lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);
}

- (void)controlTextDidChange:(NSNotification *)notification {
    [self pushTextToEngine];
}

- (BOOL)control:(NSControl *)control textView:(NSTextView *)textView doCommandBySelector:(SEL)selector {
    if (selector == @selector(insertNewline:)) {
        [self pushTextToEngine];
        SMS3DTextInputSubmit();
        [self.window makeFirstResponder:self];
        return YES;
    }
    if (selector == @selector(cancelOperation:)) {
        SMS3DTextInputCancel();
        [self.window makeFirstResponder:self];
        return YES;
    }
    if (selector == @selector(moveLeft:) || selector == @selector(moveRight:) ||
        selector == @selector(moveToBeginningOfLine:) || selector == @selector(moveToEndOfLine:)) {
        dispatch_async(dispatch_get_main_queue(), ^{ [self pushTextToEngine]; });
    }
    return NO;
}

- (int)engineKeyForEvent:(NSEvent *)event {
    switch (event.keyCode) {
    case 13:return SMS3DMacKeyW;
    case 0:return SMS3DMacKeyA;
    case 1:return SMS3DMacKeyS;
    case 2:return SMS3DMacKeyD;
    case 49:return SMS3DMacKeySpace;
    case 17:return SMS3DMacKeyT;
    case 44:return SMS3DMacKeySlash;
    default:return -1;
    }
}

- (void)keyDown:(NSEvent *)event {
    const int key = [self engineKeyForEvent:event];
    if (key < 0) { [super keyDown:event]; return; }
    SMS3DMacKey(key, true);
}

- (void)keyUp:(NSEvent *)event {
    const int key = [self engineKeyForEvent:event];
    if (key < 0) { [super keyUp:event]; return; }
    SMS3DMacKey(key, false);
}

- (void)flagsChanged:(NSEvent *)event {
    const BOOL pressed = (event.modifierFlags & NSEventModifierFlagShift) != 0;
    SMS3DMacKey(SMS3DMacKeyShift, pressed);
    [super flagsChanged:event];
}

- (NSPoint)enginePositionForEvent:(NSEvent *)event {
    NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    NSPoint backingPoint = [self convertPointToBacking:point];
    NSRect backingBounds = [self convertRectToBacking:self.bounds];
    return NSMakePoint(backingPoint.x - backingBounds.origin.x,
        backingBounds.size.height - (backingPoint.y - backingBounds.origin.y));
}

- (void)mouseDown:(NSEvent *)event {
    [self.window makeFirstResponder:self];
    NSPoint point = [self enginePositionForEvent:event];
    SMS3DMacMouseDown(point.x, point.y, false);
}

- (void)mouseUp:(NSEvent *)event {
    NSPoint point = [self enginePositionForEvent:event];
    SMS3DMacMouseUp(point.x, point.y, false);
}

- (void)rightMouseDown:(NSEvent *)event {
    NSPoint point = [self enginePositionForEvent:event];
    SMS3DMacMouseDown(point.x, point.y, true);
}

- (void)rightMouseUp:(NSEvent *)event {
    NSPoint point = [self enginePositionForEvent:event];
    SMS3DMacMouseUp(point.x, point.y, true);
}

- (void)mouseMoved:(NSEvent *)event {
    NSPoint point = [self enginePositionForEvent:event];
    SMS3DMacMouseMove(point.x, point.y);
}

- (void)mouseDragged:(NSEvent *)event { [self mouseMoved:event]; }
- (void)rightMouseDragged:(NSEvent *)event { [self mouseMoved:event]; }

- (void)scrollWheel:(NSEvent *)event {
    const double delta = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY / 10.0 : event.scrollingDeltaY;
    SMS3DMacScroll((float)delta);
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (self.trackingArea) [self removeTrackingArea:self.trackingArea];
    self.trackingArea = [[NSTrackingArea alloc] initWithRect:self.bounds
        options:NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:self.trackingArea];
}

@end
