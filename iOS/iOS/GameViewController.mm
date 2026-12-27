#import <OpenGLES/ES3/gl.h>
#import "GameViewController.h"
#import "SMS3DBridge.h"
#include "../Shared/FrameBudget.h"

#import <UIKit/UIKit.h>
#include <algorithm>
#include <vector>

@interface GameViewController () <GLKViewDelegate, UITextFieldDelegate>
@property(nonatomic, strong) EAGLContext *context;
@property(nonatomic, strong) UITextField *textField;
@property(nonatomic, strong) UILabel *statusLabel;
@property(nonatomic, strong) NSMapTable<UITouch *, NSNumber *> *touchIdentifiers;
@property(nonatomic, assign) NSInteger nextTouchIdentifier;
@property(nonatomic, assign) uint32_t lastTextRevision;
@property(nonatomic, assign) uint32_t lastKeyboardRequest;
@property(nonatomic, assign) BOOL synchronizingText;
@property(nonatomic, assign) BOOL engineFailed;
@property(nonatomic, assign) BOOL restoreKeyboard;
@property(nonatomic, assign) NSInteger thermalFrames;
@property(nonatomic, assign) int thermalFloor;
@end

@implementation GameViewController

- (void)loadView {
    self.view = [[GLKView alloc] initWithFrame:UIScreen.mainScreen.bounds];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.preferredFramesPerSecond = FrameBudget::target;
    self.pauseOnWillResignActive = YES;
    self.resumeOnDidBecomeActive = YES;
    self.touchIdentifiers = [NSMapTable strongToStrongObjectsMapTable];
    self.lastTextRevision = UINT32_MAX;

    GLKView *view = (GLKView *)self.view;
    view.delegate = self;
    view.multipleTouchEnabled = YES;
    view.contentScaleFactor = UIScreen.mainScreen.scale;
    view.drawableColorFormat = GLKViewDrawableColorFormatRGBA8888;
    view.drawableDepthFormat = GLKViewDrawableDepthFormat24;
    view.drawableStencilFormat = GLKViewDrawableStencilFormat8;
    view.drawableMultisample = GLKViewDrawableMultisampleNone;

    self.context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES3];
    if (!self.context) {
        self.engineFailed = YES;
        [self showStatus:@"此设备不支持 OpenGL ES 3.0"];
        return;
    }
    view.context = self.context;
    [EAGLContext setCurrentContext:self.context];

    [self configureTextField];
    [self configureStatusLabel];
    SMS3DSetRootViewController((__bridge void *)self);

    NSString *documents = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
    // A top-level Resources directory changes CFBundle's search path for Info.plist.
    NSString *bundleResources = [NSBundle.mainBundle.bundlePath stringByAppendingPathComponent:@"MapData"];
    SMS3DSetPaths(bundleResources.UTF8String, documents.UTF8String);

    NSNotificationCenter *notifications = NSNotificationCenter.defaultCenter;
    [notifications addObserver:self selector:@selector(applicationDidBecomeActive:) name:UIApplicationDidBecomeActiveNotification object:nil];
    [notifications addObserver:self selector:@selector(applicationWillResignActive:) name:UIApplicationWillResignActiveNotification object:nil];
    [notifications addObserver:self selector:@selector(keyboardWillChangeFrame:) name:UIKeyboardWillChangeFrameNotification object:nil];
    [notifications addObserver:self selector:@selector(keyboardWillHide:) name:UIKeyboardWillHideNotification object:nil];
}

- (void)dealloc {
    [NSNotificationCenter.defaultCenter removeObserver:self];
    SMS3DStop();
    SMS3DSetRootViewController(nullptr);
    [EAGLContext setCurrentContext:nil];
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    self.statusLabel.frame = CGRectInset(self.view.bounds, 24, 24);
    [self startEngineIfNeeded];
    if (self.context && SMS3DIsReady()) {
        [EAGLContext setCurrentContext:self.context];
        [(GLKView *)self.view bindDrawable];
        SMS3DResize((int)[(GLKView *)self.view drawableWidth], (int)[(GLKView *)self.view drawableHeight]);
    }
}

- (void)startEngineIfNeeded {
    if (self.engineFailed || SMS3DIsReady() || !self.context) return;
    GLKView *view = (GLKView *)self.view;
    if (CGRectIsEmpty(view.bounds)) return;
    [EAGLContext setCurrentContext:self.context];
    [view bindDrawable];
    if (view.drawableWidth <= 0 || view.drawableHeight <= 0) return;
    [self showStatus:@"正在加载深中 3D 地图…"];
    if (SMS3DStart((int)view.drawableWidth, (int)view.drawableHeight)) {
        self.statusLabel.hidden = YES;
    } else {
        self.engineFailed = YES;
        NSString *message = [NSString stringWithUTF8String:SMS3DLastError()];
        [self showStatus:[@"地图初始化失败：\n" stringByAppendingString:message]];
    }
}

- (void)configureStatusLabel {
    self.statusLabel = [[UILabel alloc] initWithFrame:CGRectInset(self.view.bounds, 24, 24)];
    self.statusLabel.numberOfLines = 0;
    self.statusLabel.textAlignment = NSTextAlignmentCenter;
    self.statusLabel.textColor = UIColor.whiteColor;
    self.statusLabel.backgroundColor = [UIColor.blackColor colorWithAlphaComponent:0.75];
    self.statusLabel.userInteractionEnabled = NO;
    [self.view addSubview:self.statusLabel];
}

- (void)showStatus:(NSString *)text {
    if (!self.statusLabel) [self configureStatusLabel];
    self.statusLabel.text = text;
    self.statusLabel.hidden = NO;
}

- (void)configureTextField {
    self.textField = [[UITextField alloc] initWithFrame:CGRectMake(0, 0, 1, 1)];
    self.textField.delegate = self;
    self.textField.alpha = 0.01;
    self.textField.textColor = UIColor.clearColor;
    self.textField.tintColor = UIColor.clearColor;
    self.textField.backgroundColor = UIColor.clearColor;
    self.textField.autocorrectionType = UITextAutocorrectionTypeNo;
    self.textField.autocapitalizationType = UITextAutocapitalizationTypeNone;
    self.textField.spellCheckingType = UITextSpellCheckingTypeNo;
    self.textField.smartDashesType = UITextSmartDashesTypeNo;
    self.textField.smartQuotesType = UITextSmartQuotesTypeNo;
    self.textField.smartInsertDeleteType = UITextSmartInsertDeleteTypeNo;
    self.textField.returnKeyType = UIReturnKeyDone;
    self.textField.userInteractionEnabled = YES;
    self.textField.accessibilityElementsHidden = YES;
    [self.textField addTarget:self action:@selector(textFieldEditingChanged:) forControlEvents:UIControlEventEditingChanged];
    [self.view addSubview:self.textField];
}

- (void)update {
    if (self.context && SMS3DIsReady()) {
        if (self.thermalFrames++ % 30 == 0) {
            NSProcessInfo *state = NSProcessInfo.processInfo;
            self.thermalFloor = state.thermalState >= NSProcessInfoThermalStateCritical ? 3 :
                state.thermalState >= NSProcessInfoThermalStateSerious ? 2 : (state.lowPowerModeEnabled ? 1 : 0);
        }
        SMS3DFrameTick(self.timeSinceLastUpdate, self.thermalFloor);
        GLKView *view = (GLKView *)self.view;
        GLKViewDrawableMultisample desired = SMS3DSmoothEdges() ?
            GLKViewDrawableMultisample4X : GLKViewDrawableMultisampleNone;
        if (view.drawableMultisample != desired && !CGRectIsEmpty(view.bounds)) {
            // Reconfigure between frames so GLKit can resolve the old frame before release.
            [EAGLContext setCurrentContext:self.context];
            [view deleteDrawable];
            view.drawableMultisample = desired;
            [view bindDrawable];
            if (desired == GLKViewDrawableMultisample4X &&
                (view.drawableWidth <= 0 || view.drawableHeight <= 0 ||
                 glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)) {
                SMS3DDisableSmoothEdges();
                [view deleteDrawable];
                view.drawableMultisample = GLKViewDrawableMultisampleNone;
                [view bindDrawable];
            }
            if (view.drawableWidth > 0 && view.drawableHeight > 0)
                SMS3DResize((int)view.drawableWidth, (int)view.drawableHeight);
        }
    }
    [self synchronizeTextInput];
}

- (void)glkView:(GLKView *)view drawInRect:(CGRect)rect {
    // 首次布局时可能还没有可用的绘图缓冲区。在首帧就绪后再尝试启动。
    if (!SMS3DIsReady()) [self startEngineIfNeeded];
    if (!self.context || !SMS3DIsReady()) return;
    [EAGLContext setCurrentContext:self.context];
    SMS3DRender();
}

- (void)applicationDidBecomeActive:(NSNotification *)notification {
    self.preferredFramesPerSecond = FrameBudget::target;
    self.paused = NO;
    SMS3DSetActive(true);
}

- (void)applicationWillResignActive:(NSNotification *)notification {
    self.restoreKeyboard = self.textField.isFirstResponder;
    [self.textField resignFirstResponder];
    [self.touchIdentifiers removeAllObjects];
    SMS3DSetActive(false);
}

- (void)synchronizeTextInput {
    if (!SMS3DIsReady()) return;
    const uint32_t revision = SMS3DTextInputRevision();
    const uint32_t request = SMS3DTextInputKeyboardRequest();
    if (revision != self.lastTextRevision) {
        self.lastTextRevision = revision;
        [self copyTextFromEngine];
    }
    if (!self.view.window.isKeyWindow || UIApplication.sharedApplication.applicationState != UIApplicationStateActive) return;
    if (SMS3DTextInputActive()) {
        if (request != self.lastKeyboardRequest || self.restoreKeyboard) {
            [self copyTextFromEngine];
            if (self.textField.isFirstResponder || [self.textField becomeFirstResponder]) {
                self.lastKeyboardRequest = request;
                self.restoreKeyboard = NO;
            }
        }
    } else {
        self.restoreKeyboard = NO;
        self.lastKeyboardRequest = request;
        if (self.textField.isFirstResponder) [self.textField resignFirstResponder];
        if (!self.isFirstResponder && !self.presentedViewController) [self becomeFirstResponder];
    }
}

- (BOOL)canBecomeFirstResponder { return YES; }

- (void)viewWillDisappear:(BOOL)animated {
    SMS3DReleaseKeys();
    [super viewWillDisappear:animated];
}

// Text entry and system shortcuts must stay in UIKit. The engine consumes game controls only.
- (NSSet<UIPress *> *)unhandledPresses:(NSSet<UIPress *> *)presses down:(BOOL)down {
    // The Windows cross-linker lacks the clang platform availability runtime.
    if ([UIPress instancesRespondToSelector:@selector(key)]) {
        if (self.textField.isFirstResponder || SMS3DTextInputActive()) return presses;
        NSMutableSet<UIPress *> *remaining = [presses mutableCopy];
        for (UIPress *press in presses) {
            UIKey *key = press.key;
            if (!key || (down && (key.modifierFlags & (UIKeyModifierCommand|UIKeyModifierControl|UIKeyModifierAlternate)))) continue;
            if (SMS3DPhysicalKey((int)key.keyCode, down)) [remaining removeObject:press];
        }
        return remaining;
    }
    return presses;
}

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event {
    NSSet *rest = [self unhandledPresses:presses down:YES];
    if (rest.count) [super pressesBegan:rest withEvent:event];
}
- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event {
    NSSet *rest = [self unhandledPresses:presses down:NO];
    if (rest.count) [super pressesEnded:rest withEvent:event];
}
- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event {
    SMS3DReleaseKeys();
    [super pressesCancelled:presses withEvent:event];
}

- (void)copyTextFromEngine {
    NSString *text = [NSString stringWithUTF8String:SMS3DTextInputText()] ?: @"";
    if (![self.textField.text isEqualToString:text]) {
        self.synchronizingText = YES;
        self.textField.text = text;
        UITextPosition *end = self.textField.endOfDocument;
        self.textField.selectedTextRange = [self.textField textRangeFromPosition:end toPosition:end];
        self.synchronizingText = NO;
    }
}

- (void)pushTextToEngine {
    if (self.synchronizingText || !SMS3DTextInputActive()) return;
    NSString *text = self.textField.text ?: @"";
    NSInteger cursor = text.length;
    if (self.textField.selectedTextRange) {
        cursor = [self.textField offsetFromPosition:self.textField.beginningOfDocument
                                        toPosition:self.textField.selectedTextRange.start];
    }
    NSString *prefix = [text substringToIndex:cursor];
    const int cursorBytes = (int)[prefix lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
    SMS3DTextInputUpdate(text.UTF8String, cursorBytes);
}

- (void)textFieldEditingChanged:(UITextField *)sender {
    [self pushTextToEngine];
}

- (void)textFieldDidChangeSelection:(UITextField *)textField {
    [self pushTextToEngine];
}

- (BOOL)textFieldShouldReturn:(UITextField *)textField {
    [self pushTextToEngine];
    SMS3DTextInputSubmit();
    [textField resignFirstResponder];
    return NO;
}

- (NSArray<UIKeyCommand *> *)keyCommands {
    UIKeyCommand *esc=[UIKeyCommand keyCommandWithInput:UIKeyInputEscape modifierFlags:0 action:@selector(cancelTextInput)];
    if ([UIPress instancesRespondToSelector:@selector(key)]) return @[esc];
    if (SMS3DTextInputActive()) return @[esc];
    return @[esc,[UIKeyCommand keyCommandWithInput:@" " modifierFlags:0 action:@selector(jumpKey:)]];
}

- (void)jumpKey:(UIKeyCommand *)sender {
    SMS3DPhysicalKey(0x2c,true);
    SMS3DPhysicalKey(0x2c,false);
}

- (void)cancelTextInput {
    SMS3DTextInputCancel();
    [self.textField resignFirstResponder];
}

- (void)keyboardWillChangeFrame:(NSNotification *)notification {
    CGRect frame = [notification.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
    CGRect inView = [self.view convertRect:frame fromView:nil];
    CGFloat overlap = MAX(0, CGRectGetMaxY(self.view.bounds) - CGRectGetMinY(inView));
    SMS3DSetKeyboardHeight((int)round(overlap * self.view.contentScaleFactor));
}

- (void)keyboardWillHide:(NSNotification *)notification {
    SMS3DSetKeyboardHeight(0);
}

- (NSInteger)identifierForTouch:(UITouch *)touch create:(BOOL)create {
    NSNumber *existing = [self.touchIdentifiers objectForKey:touch];
    if (existing || !create) return existing ? existing.integerValue : -1;
    for (NSInteger attempt = 0; attempt < 64; ++attempt) {
        NSInteger candidate = self.nextTouchIdentifier;
        self.nextTouchIdentifier = (self.nextTouchIdentifier + 1) % 64;
        if (![self.touchIdentifiers.objectEnumerator.allObjects containsObject:@(candidate)]) {
            [self.touchIdentifiers setObject:@(candidate) forKey:touch];
            return candidate;
        }
    }
    return -1;
}

- (void)handleTouches:(NSSet<UITouch *> *)touches allTouches:(NSSet<UITouch *> *)allTouches action:(int)action {
    if (action == SMS3DTouchDown) {
        for (UITouch *touch in touches) [self identifierForTouch:touch create:YES];
    }
    NSArray<UITouch *> *all = allTouches.allObjects;
    for (UITouch *changed in touches) {
        std::vector<SMS3DTouchPoint> points;
        int changedIndex = 0;
        for (UITouch *touch in all) {
            const NSInteger identifier = [self identifierForTouch:touch create:NO];
            if (identifier < 0) continue;
            CGPoint location = [touch locationInView:self.view];
            const CGFloat scale = self.view.contentScaleFactor;
            if (touch == changed) changedIndex = (int)points.size();
            points.push_back({(int32_t)identifier, (float)(location.x * scale), (float)(location.y * scale)});
        }
        if (points.empty() && action == SMS3DTouchCancel) {
            CGPoint location = [changed locationInView:self.view];
            points.push_back({0, (float)location.x, (float)location.y});
        }
        if (!points.empty()) SMS3DTouch(action, changedIndex, points.data(), (int)points.size());
        if (action == SMS3DTouchUp || action == SMS3DTouchCancel) {
            [self.touchIdentifiers removeObjectForKey:changed];
        }
    }
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self handleTouches:touches allTouches:event.allTouches action:SMS3DTouchDown];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self handleTouches:touches allTouches:event.allTouches action:SMS3DTouchMove];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self handleTouches:touches allTouches:event.allTouches action:SMS3DTouchUp];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self handleTouches:touches allTouches:event.allTouches action:SMS3DTouchCancel];
}

@end
