/* iOS: the app goes on for about 30 seconds after the player left it, instead of about five. For whoever goes to a messenger to send a code
   (net_away): the router would forget the port meanwhile. */
#import <UIKit/UIKit.h>
static UIBackgroundTaskIdentifier task;     /* 0: none */
void stay_no_more(void) { if (task) [[NSClassFromString(@"UIApplication") sharedApplication] endBackgroundTask:task]; task = 0; }
void stay_a_while(void) {
    if (task == 0) task = [[NSClassFromString(@"UIApplication") sharedApplication] beginBackgroundTaskWithName:@"code" expirationHandler:^{ stay_no_more(); }];
}

/* PORTRAIT MODE was changed (touch.c): the system asks again how the screen may turn, and turns it. */
int portrait_mode(void);
static void turn(UIDeviceOrientation held) {
    for (UIScene* s in [[NSClassFromString(@"UIApplication") sharedApplication] connectedScenes]) if ([s isKindOfClass:NSClassFromString(@"UIWindowScene")]) {
        if (@available(iOS 16, *)) {
            for (UIWindow* w in ((UIWindowScene*)s).windows) [w.rootViewController setNeedsUpdateOfSupportedInterfaceOrientations];
            /* the system only turns by itself once the phone is moved, so it is asked to, unless the phone is held across */
            if (portrait_mode() && UIDeviceOrientationIsLandscape(held)) continue;
            UIWindowSceneGeometryPreferencesIOS* to = [[NSClassFromString(@"UIWindowSceneGeometryPreferencesIOS") alloc] initWithInterfaceOrientations:portrait_mode() ? UIInterfaceOrientationMaskPortrait : UIInterfaceOrientationMaskLandscape];
            [(UIWindowScene*)s requestGeometryUpdateWithPreferences:to errorHandler:^(NSError* e) { NSLog(@"the screen stays as it is: %@", e); }];
        }
    }
    if (@available(iOS 16, *)) return;
    [NSClassFromString(@"UIViewController") attemptRotationToDeviceOrientation];
}
void screen_turns(void) {
    UIDevice* d = [NSClassFromString(@"UIDevice") currentDevice];
    [d beginGeneratingDeviceOrientationNotifications];        /* how it is held is only known a moment after somebody asks */
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 3), dispatch_get_main_queue(), ^{ turn(d.orientation); [d endGeneratingDeviceOrientationNotifications]; });
}
