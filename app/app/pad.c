#include "pad.h"

#include <stdlib.h>

#include <orbis/libkernel.h>

/* The bits of the pad's buttons that the app reads. The pad also reports
   bits of the system's: the PS button (0x10000), and
   SCE_PAD_BUTTON_INTERCEPTED (0x80000000) while the system has the pad
   (its menus, the home screen), when the rest is not the user's input. */
#define PAD_APP_BUTTONS (ORBIS_PAD_BUTTON_L3 | ORBIS_PAD_BUTTON_R3 | ORBIS_PAD_BUTTON_OPTIONS \
    | ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_RIGHT | ORBIS_PAD_BUTTON_DOWN | ORBIS_PAD_BUTTON_LEFT \
    | ORBIS_PAD_BUTTON_L2 | ORBIS_PAD_BUTTON_R2 | ORBIS_PAD_BUTTON_L1 | ORBIS_PAD_BUTTON_R1 \
    | ORBIS_PAD_BUTTON_TRIANGLE | ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_CROSS | ORBIS_PAD_BUTTON_SQUARE \
    | ORBIS_PAD_BUTTON_TOUCH_PAD)
#define PAD_BUTTON_INTERCEPTED 0x80000000u
_Static_assert(!(PAD_APP_BUTTONS & (PAD_RSTICK_UP | PAD_RSTICK_DOWN | PAD_RSTICK_RIGHT)),
               "stick keys on bits of buttons");

#define STICK_CENTRE   128
#define STICK_PUSHED   50 /* from the centre */
#define POLL_MS        16

static int g_pad = -1;

void pad_open(int user)
{
    scePadInit();
    g_pad = scePadOpen(user, 0, 0, NULL);
}

/* The sticks as keys, in the one direction a stick is pushed the most: a
   push to the right that drifts up stays Right. */
static unsigned int sticks_as_keys(const OrbisPadData* data)
{
    unsigned int b = 0;
    int x = (int)data->leftStick.x - STICK_CENTRE, y = (int)data->leftStick.y - STICK_CENTRE;
    if(abs(x) > abs(y))
    {
        if(x < -STICK_PUSHED) b |= ORBIS_PAD_BUTTON_LEFT;
        if(x >  STICK_PUSHED) b |= ORBIS_PAD_BUTTON_RIGHT;
    }
    else
    {
        if(y < -STICK_PUSHED) b |= ORBIS_PAD_BUTTON_UP;
        if(y >  STICK_PUSHED) b |= ORBIS_PAD_BUTTON_DOWN;
    }
    int rx = (int)data->rightStick.x - STICK_CENTRE, ry = (int)data->rightStick.y - STICK_CENTRE;
    if(abs(rx) > abs(ry))
    {
        if(rx > STICK_PUSHED) b |= PAD_RSTICK_RIGHT;
    }
    else
    {
        if(ry < -STICK_PUSHED) b |= PAD_RSTICK_UP;
        if(ry >  STICK_PUSHED) b |= PAD_RSTICK_DOWN;
    }
    return b;
}

/* The keys held now. None while the system has the pad, or if the pad
   cannot be read. */
static unsigned int read_keys(void)
{
    OrbisPadData data;
    if(scePadReadState(g_pad, &data) < 0 || (data.buttons & PAD_BUTTON_INTERCEPTED))
        return 0;
    return (data.buttons & PAD_APP_BUTTONS) | sticks_as_keys(&data);
}

/* Polls at about 60 Hz, so that a menu does not keep a CPU core busy. */
unsigned int pad_wait(unsigned int timeout_ms)
{
    while(read_keys())
        sceKernelUsleep(POLL_MS * 1000);
    unsigned int keys, waited_ms = 0;
    while(!(keys = read_keys()))
    {
        if(timeout_ms && waited_ms >= timeout_ms)
            return 0;
        sceKernelUsleep(POLL_MS * 1000);
        waited_ms += POLL_MS;
    }
    return keys;
}
