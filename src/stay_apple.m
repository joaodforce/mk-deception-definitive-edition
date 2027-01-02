/* iOS: the app goes on for about 30 seconds after the player left it, instead of about five. For whoever goes to a messenger to send a code
   (net_away): the router would forget the port meanwhile. */
#import <UIKit/UIKit.h>
static UIBackgroundTaskIdentifier task;     /* 0: none */
void stay_no_more(void) { if (task) [[NSClassFromString(@"UIApplication") sharedApplication] endBackgroundTask:task]; task = 0; }
void stay_a_while(void) {
    if (task == 0) task = [[NSClassFromString(@"UIApplication") sharedApplication] beginBackgroundTaskWithName:@"code" expirationHandler:^{ stay_no_more(); }];
}

/* PORTRAIT MODE was changed (touch.c): the system asks again how the screen may turn, and turns it. */
void screen_turns(void) {
    for (UIScene* s in [[NSClassFromString(@"UIApplication") sharedApplication] connectedScenes]) if ([s isKindOfClass:NSClassFromString(@"UIWindowScene")]) for (UIWindow* w in ((UIWindowScene*)s).windows) {
        if (@available(iOS 16, *)) [w.rootViewController setNeedsUpdateOfSupportedInterfaceOrientations];
    }
    if (@available(iOS 16, *)) return;
    [NSClassFromString(@"UIViewController") attemptRotationToDeviceOrientation];
}
