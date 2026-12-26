/* Haptics for a DualSense through Apple's Game Controller framework, on the Mac, iPhone, iPad and Apple TV. SDL's own rumble there is
   one endless hum that is turned up and down, and on the Mac a message to the gamepad itself; neither runs while this does. All work
   happens on a queue of its own, as starting the engine can take many milliseconds. */
#include "host_data.h"
#import <CoreHaptics/CoreHaptics.h>
#import <GameController/GameController.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "haptics.h"

static uint64_t now_ns(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }

@interface MKDHaptics : NSObject
@property(strong) GCController* gamepad;
@property(strong) dispatch_queue_t queue;
/* these only on the queue */
@property(strong) CHHapticEngine* engine;
@property(strong) NSMutableDictionary<NSNumber*, id<CHHapticPatternPlayer>>* players;
@property(strong) NSMutableSet<NSNumber*>* portals;
@property BOOL runs;
@property int failures;
@end
@implementation MKDHaptics {
@public
    atomic_int works;
}
- (void)failed:(NSString*)what error:(NSError*)error {
    if (getenv("MKD_INPUT")) fprintf(stderr, "haptics: %s: %s\n", what.UTF8String, error.localizedDescription.UTF8String ?: "nothing said");
    self.runs = NO;
    [self.players removeAllObjects];
    if (++self.failures >= 3) atomic_store(&works, 0);      /* the ordinary rumble takes over */
}
- (BOOL)start {
    if (self.runs) return YES;
    NSError* error = nil;
    if (self.engine == nil) {
        GCDeviceHaptics* haptics = self.gamepad.haptics;
        GCHapticsLocality where = [haptics.supportedLocalities containsObject:GCHapticsLocalityHandles] ? GCHapticsLocalityHandles : GCHapticsLocalityDefault;
        CHHapticEngine* engine = [haptics createEngineWithLocality:where];
        if (engine == nil) { [self failed:@"no engine" error:nil]; return NO; }
        engine.playsHapticsOnly = YES;
        engine.autoShutdownEnabled = NO;        /* or the first hit after a quiet moment would come late */
        __weak MKDHaptics* weak = self;
        /* Stopped: the game was left, or the gamepad is gone. The next hit starts it again, or fails and falls back. */
        engine.stoppedHandler = ^(CHHapticEngineStoppedReason reason) {
            MKDHaptics* me = weak;
            if (me) dispatch_async(me.queue, ^{ me.runs = NO; });
        };
        engine.resetHandler = ^{
            MKDHaptics* me = weak;
            if (me) dispatch_async(me.queue, ^{ me.runs = NO; [me.players removeAllObjects]; });
        };
        self.engine = engine;
    }
    if (![self.engine startAndReturnError:&error]) { self.engine = nil; [self failed:@"the engine does not start" error:error]; return NO; }
    self.runs = YES;
    return YES;
}
- (id<CHHapticPatternPlayer>)playerOf:(HapticPattern)p name:(NSNumber*)name error:(NSError**)error {
    id<CHHapticPatternPlayer> player = self.players[name];
    if (player) return player;
    NSMutableArray* events = [NSMutableArray array];
    NSMutableArray* curves = [NSMutableArray array];
    float most = 0;
    for (int i = 0; i < p.points; i++) most = MAX(most, p.point[i].level);
    if (p.tap > 0) [events addObject:[[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticTransient parameters:@[
        [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:p.tap],
        [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:p.tap_sharp]] relativeTime:0]];
    if (most > 0) {
        [events addObject:[[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous parameters:@[
            [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:most],
            [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:p.body_sharp]] relativeTime:0 duration:p.point[p.points - 1].at]];
        NSMutableArray* points = [NSMutableArray array];       /* a curve moves the whole pattern; whatever has a tap starts at its strongest */
        for (int i = 0; i < p.points; i++) [points addObject:[[CHHapticParameterCurveControlPoint alloc] initWithRelativeTime:p.point[i].at value:p.point[i].level / most]];
        [curves addObject:[[CHHapticParameterCurve alloc] initWithParameterID:CHHapticDynamicParameterIDHapticIntensityControl controlPoints:points relativeTime:0]];
    }
    CHHapticPattern* pattern = [[CHHapticPattern alloc] initWithEvents:events parameterCurves:curves error:error];
    player = pattern ? [self.engine createPlayerWithPattern:pattern error:error] : nil;
    if (player == nil) return nil;
    if (self.players.count >= 64) [self.players removeAllObjects];
    self.players[name] = player;
    return player;
}
@end

static NSHashTable<GCController*>* taken;       /* weak ones, by a gamepad that plays already */

static unsigned int held_on(GCExtendedGamepad* g) {
    GCControllerButtonInput* b[10] = {g.buttonA, g.buttonB, g.buttonX, g.buttonY, g.dpad.up, g.dpad.down, g.dpad.left, g.dpad.right, g.leftShoulder, g.rightShoulder};
    unsigned int held = 0;
    for (int i = 0; i < 10; i++) if (b[i].isPressed) held |= 1u << i;
    return held;
}
/* SDL does not say which of Apple's gamepads one of its own is. The only DualSense is that; of several it is the one on which the same buttons are held. */
void* apple_haptics_find(unsigned int held, int alone) {
    @autoreleasepool {
        GCController* found = nil;
        int count = 0, same = 0;
        if (taken == nil) taken = [NSHashTable weakObjectsHashTable];
        for (GCController* c in GCController.controllers) {
            if (c.extendedGamepad == nil || ![c.productCategory hasPrefix:@"DualSense"] || [taken containsObject:c]) continue;
            count++;
            if (alone || held_on(c.extendedGamepad) == held) { found = c; same++; }
        }
        if (same != 1 || (alone && count != 1)) return 0;
        if (found.haptics.supportedLocalities.count == 0) return 0;
        MKDHaptics* h = [MKDHaptics new];
        h.gamepad = found; h.players = [NSMutableDictionary dictionary]; h.portals = [NSMutableSet set];
        h.queue = dispatch_queue_create("haptics", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
        atomic_store(&h->works, 1);
        [taken addObject:found];
        if (getenv("MKD_INPUT")) fprintf(stderr, "haptics: %s, at %s\n", found.vendorName.UTF8String, [found.haptics.supportedLocalities.allObjects componentsJoinedByString:@", "].UTF8String);
        dispatch_async(h.queue, ^{ [h start]; });       /* so that the first hit does not have to wait for it */
        return (void*)CFBridgingRetain(h);
    }
}
void apple_haptics_close(void* a) {
    @autoreleasepool {
        MKDHaptics* h = CFBridgingRelease(a);
        [taken removeObject:h.gamepad];
        dispatch_async(h.queue, ^{ [h.players removeAllObjects]; h.engine.stoppedHandler = ^(CHHapticEngineStoppedReason r) {}; [h.engine stopWithCompletionHandler:nil]; h.engine = nil; });
    }
}
int apple_haptics_works(void* a) { return atomic_load(&((__bridge MKDHaptics*)a)->works); }
void apple_haptics_play(void* a, unsigned int name, const HapticPattern* pattern, int portal) {
    @autoreleasepool {
        MKDHaptics* h = (__bridge MKDHaptics*)a;
        HapticPattern p = *pattern;
        uint64_t asked = now_ns();
        dispatch_async(h.queue, ^{ @autoreleasepool {
            for (int go = 0; go < 2; go++) {
                NSError* error = nil;
                if (![h start]) return;
                if (now_ns() - asked > 100000000) return;       /* a hit that is felt late is worse than none */
                id<CHHapticPatternPlayer> player = [h playerOf:p name:@(name) error:&error];
                if (portal) [h.portals addObject:@(name)];
                if (player && [player startAtTime:CHHapticTimeImmediate error:&error]) { h.failures = 0; return; }
                [h failed:@"not played" error:error];
            }
        } });
    }
}
void apple_haptics_stop(void* a, int only_portal) {
    @autoreleasepool {
        MKDHaptics* h = (__bridge MKDHaptics*)a;
        dispatch_async(h.queue, ^{
            for (NSNumber* name in h.players) if (!only_portal || [h.portals containsObject:name]) [h.players[name] stopAtTime:CHHapticTimeImmediate error:nil];
        });
    }
}
