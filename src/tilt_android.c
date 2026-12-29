/* Which way is down, for steering by tilting an Android device: tilt_apple.m for the rest. The system's own sensor for gravity works it out
   from the gyroscope and the accelerometer together; a device without one has at least the accelerometer. */
#include "touch.h"
#include "host_data.h"

enum { GRAVITY = 9 };       /* Android's number for it, which SDL has no name for */
static SDL_SensorID which(void) {
    static SDL_SensorID found; static int looked;
    if (looked++) return found;
    if (!SDL_InitSubSystem(SDL_INIT_SENSOR)) return 0;
    int n = 0; SDL_SensorID* all = SDL_GetSensors(&n);
    for (int i = 0; i < n; i++) if (SDL_GetSensorNonPortableTypeForID(all[i]) == GRAVITY) { found = all[i]; break; }
    for (int i = 0; i < n && found == 0; i++) if (SDL_GetSensorTypeForID(all[i]) == SDL_SENSOR_ACCEL) found = all[i];
    SDL_free(all);
    return found;
}
static SDL_Sensor* sensor;

int tilt_there(void) { return which() != 0; }
void tilt_wanted(int on) {
    if (on == (sensor != 0) || (on && !tilt_there())) return;
    if (on) sensor = SDL_OpenSensor(which()); else { SDL_CloseSensor(sensor); sensor = 0; }
}
int tilt_down(float down[3]) {
    float up[3];        /* it tells what holds the device up */
    if (sensor == 0 || !SDL_GetSensorData(sensor, up, 3)) return 0;
    float length = SDL_sqrtf(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
    if (length < 1) return 0;
    for (int i = 0; i < 3; i++) down[i] = -up[i] / length;
    return 1;
}
