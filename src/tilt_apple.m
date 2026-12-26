/* Which way is down, for steering by tilting an iPhone or iPad. The system works it out from the gyroscope and the accelerometer
   together, so a shake or a push counts for little. It needs no permission. It only runs while somebody races with it. */
#import <CoreMotion/CoreMotion.h>
#include "touch.h"

static CMMotionManager* sensor(void) { static CMMotionManager* m; if (m == nil) m = [CMMotionManager new]; return m; }

int tilt_there(void) { static int there = -1; if (there < 0) there = sensor().deviceMotionAvailable; return there; }
void tilt_wanted(int on) {
    static int is;
    if (on == is || (on && !tilt_there())) return;
    is = on;
    if (!on) { [sensor() stopDeviceMotionUpdates]; return; }
    sensor().deviceMotionUpdateInterval = 1 / 100.0;
    [sensor() startDeviceMotionUpdates];
}
int tilt_down(float down[3]) {
    CMDeviceMotion* now = sensor().deviceMotion;
    if (now == nil) return 0;
    down[0] = now.gravity.x; down[1] = now.gravity.y; down[2] = now.gravity.z;
    return 1;
}
