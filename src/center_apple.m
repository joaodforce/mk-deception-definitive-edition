/* Game Center itself, see center.h. Everything here happens on the main thread, apart from what arrives, which waits in a queue.
   No classes of our own in the program: snapshot.c puts back the segment they would be in, so the one that Apple calls is made while it runs. */
#import <GameKit/GameKit.h>
#import <objc/runtime.h>
#include <os/lock.h>
#include <stdio.h>
#include <string.h>
#include "host_data.h"
#include "center.h"
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#define VIEW NSViewController
#else
#import <UIKit/UIKit.h>
#define VIEW UIViewController
#endif

enum { ROOM = 256, OWN_UDP_LIMIT = CENTER_MOST };
static int state, side, found, connecting, lost, watched;
static char why[160];
static void *listener, *match, *invite, *sign_in;        /* objects, held by CFBridgingRetain */
static struct { int size; unsigned char what[OWN_UDP_LIMIT]; } arrived[ROOM];
static unsigned int first, next;
static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
static NSString* const WORKED = @"GameCenter";

static void keep(void** at, id _Nullable what) { if (*at) CFRelease(*at); *at = what ? (void*)CFBridgingRetain(what) : 0; }
#define HELD(type, at) ((__bridge type*)(at))
#define AS(protocol, at) ((__bridge id<protocol>)(at))
static void say(NSError* e) { snprintf(why, sizeof why, "%s", e.localizedDescription.UTF8String ?: "Game Center did not answer"); if (e) fprintf(stderr, "Game Center: %s (%s %ld)\n", why, e.domain.UTF8String, (long)e.code); }

/* ---- Apple's own pages over the game ---- */
#if TARGET_OS_OSX
static void* dialogs;
static int show(VIEW* v) {
    if (dialogs == 0) keep(&dialogs, [GKDialogController sharedDialogController]);
    HELD(GKDialogController, dialogs).parentWindow = NSApp.mainWindow ?: NSApp.windows.firstObject;
    return [HELD(GKDialogController, dialogs) presentViewController:(NSViewController<GKViewController>*)v];
}
static void hide(VIEW* v) { (void)v; [HELD(GKDialogController, dialogs) dismiss:nil]; }
#else
static int show(VIEW* v) {
    for (UIScene* s in UIApplication.sharedApplication.connectedScenes) if ([s isKindOfClass:UIWindowScene.class]) for (UIWindow* w in ((UIWindowScene*)s).windows) if (w.rootViewController && (w.isKeyWindow || ((UIWindowScene*)s).windows.count == 1)) {
        UIViewController* top = w.rootViewController;
        while (top.presentedViewController) top = top.presentedViewController;
        [top presentViewController:v animated:YES completion:nil];
        return 1;
    }
    return 0;
}
static void hide(VIEW* v) { [v.presentingViewController dismissViewControllerAnimated:YES completion:nil]; }
#endif

/* ---- a match ---- */
static void drop(GKMatch* m) { m.delegate = nil; [m disconnect]; }
static void ready(void) {
    if (match && !found && connecting && HELD(GKMatch, match).expectedPlayerCount == 0 && HELD(GKMatch, match).players.count) { connecting = 0; found = side; [GKMatchmaker.sharedMatchmaker finishMatchmakingForMatch:HELD(GKMatch, match)]; }
}
static void take(GKMatch* m, int as) {
    if (match) drop(HELD(GKMatch, match));
    os_unfair_lock_lock(&lock); first = next = 0; os_unfair_lock_unlock(&lock);
    keep(&match, m); side = as; found = lost = 0; connecting = 1;
    m.delegate = AS(GKMatchDelegate, listener);
    ready();
}
static void on_main(dispatch_block_t what) { if (NSThread.isMainThread) what(); else dispatch_async(dispatch_get_main_queue(), what); }

/* the methods of the class that Apple calls */
static void got(id me, SEL s, GKMatch* m, NSData* data, GKPlayer* from) {
    if (data.length == 0 || data.length > OWN_UDP_LIMIT) return;       /* none of ours is longer */
    os_unfair_lock_lock(&lock);
    if ((__bridge void*)m == match && next - first < ROOM) { arrived[next % ROOM].size = (int)data.length; memcpy(arrived[next % ROOM].what, data.bytes, data.length); next++; }
    os_unfair_lock_unlock(&lock);
}
static void changed(id me, SEL s, GKMatch* m, GKPlayer* p, GKPlayerConnectionState to) { on_main(^{ if ((__bridge void*)m != match) return; if (to == GKPlayerStateDisconnected) lost = 1, connecting = 0; else ready(); }); }
static void failed(id me, SEL s, GKMatch* m, NSError* e) { on_main(^{ if ((__bridge void*)m == match) { say(e); lost = 1; connecting = 0; } }); }
static void asked_to_play(id me, SEL s, GKPlayer* p, GKInvite* i) { on_main(^{ keep(&invite, i); }); }
static void closed(id me, SEL s, VIEW* v) { hide(v); }
static void closed_with(id me, SEL s, VIEW* v, NSError* e) { say(e); hide(v); }
static void chosen(id me, SEL s, VIEW* v, GKMatch* m) { hide(v); take(m, CENTER_HOST); }
static void make_listener(void) {
    if (listener) return;
    Class c = objc_allocateClassPair(NSObject.class, "MKDCenter", 0);
    class_addProtocol(c, @protocol(GKMatchDelegate)); class_addProtocol(c, @protocol(GKLocalPlayerListener)); class_addProtocol(c, @protocol(GKMatchmakerViewControllerDelegate));
    class_addMethod(c, @selector(match:didReceiveData:fromRemotePlayer:), (IMP)got, "v@:@@@");
    class_addMethod(c, @selector(match:player:didChangeConnectionState:), (IMP)changed, "v@:@@q");
    class_addMethod(c, @selector(match:didFailWithError:), (IMP)failed, "v@:@@");
    class_addMethod(c, @selector(player:didAcceptInvite:), (IMP)asked_to_play, "v@:@@");
    class_addMethod(c, @selector(matchmakerViewControllerWasCancelled:), (IMP)closed, "v@:@");
    class_addMethod(c, @selector(matchmakerViewController:didFailWithError:), (IMP)closed_with, "v@:@@");
    class_addMethod(c, @selector(matchmakerViewController:didFindMatch:), (IMP)chosen, "v@:@@");
    objc_registerClassPair(c);
    keep(&listener, [c new]);
}

void apple_center_start(int asked) {
    @autoreleasepool {
        if (state == CENTER_ON || state == CENTER_STARTING) return;
        if (asked && state == CENTER_ASKING && sign_in) { show(HELD(VIEW, sign_in)); return; }
        if (!asked && (state != CENTER_OFF || ![NSUserDefaults.standardUserDefaults boolForKey:WORKED])) return;
        make_listener(); state = CENTER_STARTING; why[0] = 0;
        __block int want = asked;
        /* Apple calls this now, and again whenever the player signs in or out */
        GKLocalPlayer.localPlayer.authenticateHandler = ^(VIEW* page, NSError* e) {
            if (page) { keep(&sign_in, page); state = CENTER_ASKING; if (want) show(page); want = 0; return; }
            keep(&sign_in, nil);
            if (!GKLocalPlayer.localPlayer.isAuthenticated) { say(e); state = CENTER_FAILED; return; }
            state = CENTER_ON;
            [NSUserDefaults.standardUserDefaults setBool:YES forKey:WORKED];
            if (!watched) { watched = 1; [GKLocalPlayer.localPlayer registerListener:AS(GKLocalPlayerListener, listener)]; }
        };
    }
}
int apple_center_state(void) { return state ? state : CENTER_OFF; }
const char* apple_center_why(void) { return why[0] ? why : 0; }
int apple_center_invite(void) {
    @autoreleasepool {
        if (state != CENTER_ON || GKLocalPlayer.localPlayer.isMultiplayerGamingRestricted) return 0;
        GKMatchRequest* r = [GKMatchRequest new]; r.minPlayers = r.maxPlayers = 2;
        GKMatchmakerViewController* v = [[GKMatchmakerViewController alloc] initWithMatchRequest:r];
        if (v == nil) return 0;
        v.matchmakerDelegate = AS(GKMatchmakerViewControllerDelegate, listener);
        v.matchmakingMode = GKMatchmakingModeInviteOnly;        /* friends, never strangers */
        why[0] = 0;
        return show(v);
    }
}
int apple_center_invited(void) { return invite != 0; }
void apple_center_accept(void) {
    @autoreleasepool {
        GKInvite* i = HELD(GKInvite, invite);
        if (i == nil) return;
        connecting = 1; lost = 0; why[0] = 0;
        [GKMatchmaker.sharedMatchmaker matchForInvite:i completionHandler:^(GKMatch* m, NSError* e) { on_main(^{ if (m) take(m, CENTER_GUEST); else { say(e); connecting = 0; } }); }];
        keep(&invite, nil);
    }
}
int apple_center_connecting(void) { return connecting; }
int apple_center_found(void) { int f = found; found = 0; return f; }
void apple_center_send(const void* p, int n) {
    @autoreleasepool { if (match && !lost) [HELD(GKMatch, match) sendDataToAllPlayers:[NSData dataWithBytes:p length:(NSUInteger)n] withDataMode:GKMatchSendDataUnreliable error:nil]; }
}
int apple_center_receive(void* p, int room) {
    int n = -1;
    os_unfair_lock_lock(&lock);
    if (first != next) { n = arrived[first % ROOM].size; if (n > room) n = room; memcpy(p, arrived[first % ROOM].what, (size_t)n); first++; }
    os_unfair_lock_unlock(&lock);
    return n;
}
int apple_center_gone(void) { return (match == 0 || lost) && first == next; }
void apple_center_leave(void) {
    @autoreleasepool {
        GKMatch* m = HELD(GKMatch, match);
        keep(&match, nil); found = connecting = 0;
        if (m) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{ drop(m); });       /* so that the last packets still go out */
    }
}
