/*
 * host/ios_view.m -- the home indicator on iOS, and the notes of the
 * device's thermal state and Low Power Mode (watch_power).
 *
 * SDL's view controller either auto-hides the home indicator (and lets the
 * first swipe go home) or keeps it on screen, dimmed, and defers the swipe.
 * A game wants both, as iOS allows: the indicator hidden while playing, and
 * a swipe from the bottom edge first showing it, the second going home.
 * So the host gives SDL's controller those two answers before the window
 * is made.
 *
 * And what a blind player needs of the view: VoiceOver hands it its touches
 * (watch_reader), and the phone's short ticks (host_ios_buzz).
 */

#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include <stdio.h>

static BOOL hide_home(id self, SEL cmd)
{
    (void)self;
    (void)cmd;
    return YES;
}

static UIRectEdge defer_edges(id self, SEL cmd)
{
    (void)self;
    (void)cmd;
    return UIRectEdgeAll;
}

/* The device's thermal state and Low Power Mode on stderr, at the start and
 * at each change: a slow run's report then says whether the system was
 * holding the processors back (ios/README.md, the bench's notes). */
static void note_power(void)
{
    static const char *const thermal[4] = { "nominal", "fair", "serious", "critical" };
    NSProcessInfo *info = NSProcessInfo.processInfo;
    NSInteger t = info.thermalState;

    fprintf(stderr, "eidos: at uptime %llu ms thermal state %s, low power mode %s\n",
            (unsigned long long)(info.systemUptime * 1000.0),
            t >= 0 && t < 4 ? thermal[t] : "?", info.lowPowerModeEnabled ? "on" : "off");
}

static void watch_power(void)
{
    NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;

    note_power();
    /* queue nil: the note is written on the thread that posts it, so it
     * does not wait for the game's loop to run the main queue */
    [nc addObserverForName:NSProcessInfoThermalStateDidChangeNotification object:nil queue:nil
                usingBlock:^(NSNotification *n) { (void)n; note_power(); }];
    [nc addObserverForName:NSProcessInfoPowerStateDidChangeNotification object:nil queue:nil
                usingBlock:^(NSNotification *n) { (void)n; note_power(); }];
}

int host_ios_voiceover(void)
{
    return UIAccessibilityIsVoiceOverRunning() ? 1 : 0;
}

/* The game's view is one element that takes touches itself: with Direct Touch on (VoiceOver's rotor), a finger
 * is the game's (engine/access/touch.c).  SDL may make its view anew, so it is looked at each second. */
static void mark_view(void)
{
    static void *marked;                /* (only compared) */

    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:UIWindowScene.class]) {
            continue;
        }
        for (UIWindow *w in ((UIWindowScene *)scene).windows) {
            UIViewController *vc = w.rootViewController;

            if (vc == nil || [NSStringFromClass(vc.class) rangeOfString:@"SDL_uikit"].location == NSNotFound || (void *)vc.view == marked
                || vc.presentedViewController != nil) {
                continue;
            }
            marked = (void *)vc.view;
            vc.view.isAccessibilityElement = YES;
            vc.view.accessibilityLabel = @"Game screen";
            vc.view.accessibilityHint = @"Turn the rotor to Direct Touch, and your touches go to the game.";
            vc.view.accessibilityTraits = UIAccessibilityTraitAllowsDirectInteraction;
            UIAccessibilityPostNotification(UIAccessibilityScreenChangedNotification, vc.view);
        }
    }
}

static void watch_reader(void)
{
    [NSTimer scheduledTimerWithTimeInterval:1.0 repeats:YES block:^(NSTimer *t) {
        (void)t;
        if (UIAccessibilityIsVoiceOverRunning()) {
            mark_view();
        }
    }];
}

void host_ios_buzz(int kind)
{
    static UIImpactFeedbackGenerator *step, *bump;

    if (step == nil) {
        step = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleSoft];
        bump = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleRigid];
    }
    if (kind == 1) {
        [step impactOccurredWithIntensity:0.5];
        [step prepare];
    } else if (kind == 2) {
        [bump impactOccurredWithIntensity:0.8];
        [bump prepare];
    }
}

void host_ios_view_setup(void)
{
    Class vc = NSClassFromString(@"SDL_uikitviewcontroller");
    Method m;

    watch_power();
    watch_reader();
    if (vc == Nil) {
        return;
    }
    if ((m = class_getInstanceMethod(vc, @selector(prefersHomeIndicatorAutoHidden))) != NULL) {
        method_setImplementation(m, (IMP)hide_home);
    }
    if ((m = class_getInstanceMethod(vc, @selector(preferredScreenEdgesDeferringSystemGestures))) != NULL) {
        method_setImplementation(m, (IMP)defer_edges);
    }
}

/* An iPad turns both ways: the one-screen layout fits a tall window too. */
int host_ios_is_pad(void)
{
    return UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPad;
}
