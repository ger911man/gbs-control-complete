#include "OSDManager.h"
#include "options.h"
extern userOptions *uopt;
extern void saveUserPrefs();
extern void shiftHorizontalRight();
extern void shiftHorizontalLeft();
extern void shiftVerticalDownIF();
extern void shiftVerticalUpIF();
extern void scaleVertical(uint16_t, bool);
extern void scaleHorizontal(uint16_t, bool);
extern OSDManager osdManager;

bool osdBrightness(OSDMenuConfig &config)
{
    const int16_t STEP = 8;
    int8_t cur =  GBS::VDS_Y_OFST::read();
    if (config.onChange) {
        if (config.inc) {
            cur = MIN(cur + STEP, 127);
        } else {
            cur = MAX(-128, cur - STEP);
        }
        GBS::VDS_Y_OFST::write(cur);
    } 
    config.barLength = 256 / STEP;
    config.barActiveLength = (cur + 128 + 1) / STEP;
    return true;
}

bool osdContrast(OSDMenuConfig &config)
{
    const uint8_t STEP = 8;
    int16_t cur = GBS::ADC_RGCTRL::read();
    if (config.onChange) {
        if (uopt->enableAutoGain == 1) {
            uopt->enableAutoGain = 0;
            saveUserPrefs();
        } else {
            uopt->enableAutoGain = 0;
        }
        if (config.inc) {
            cur = MAX(0, cur - STEP);
        } else {
            cur = MIN(cur + STEP, 255);
        }
        GBS::ADC_RGCTRL::write(cur);
        GBS::ADC_GGCTRL::write(cur);
        GBS::ADC_BGCTRL::write(cur);
    }
    config.barLength = 256 / STEP;
    config.barActiveLength = (256 - cur) / STEP;
    return true;
}

/*
bool osdAutoGain(OSDMenuConfig &config)
{
    config.barLength = 2;
    if (config.onChange) {
        uopt->enableAutoGain = config.inc ? 1 : 0;
        saveUserPrefs();
    }
    if (uopt->enableAutoGain == 1) {
        config.barActiveLength = 2;
    } else {
        config.barActiveLength = 0;
    }
    return true;
}
*/

// Added by Christopher Pawliuk - August 3rd 2025
// Allows the user to toggle and adjust scanlines via the OSD.
// https://github.com/cpawliuk/gbs-control-complete
extern void enableScanlines();
extern void disableScanlines();

bool osdScanlines(OSDMenuConfig &config)
{
    uint8_t strength = uopt->scanlineStrength;

    if (config.onChange) {
        if (config.inc) {
            if (!uopt->wantScanlines) {
                uopt->wantScanlines = 1;
                strength = 0x50;
                uopt->scanlineStrength = strength;
                enableScanlines();
            } else {
                strength = (strength >= 0x10) ? (uint8_t)(strength - 0x10) : 0x00;
                uopt->scanlineStrength = strength;
                GBS::MADPT_Y_MI_OFFSET::write(strength);
                GBS::MADPT_UV_MI_OFFSET::write(strength);
            }
        } else {
            if (uopt->wantScanlines) {
                if (strength < 0x50) {
                    strength = (uint8_t)(strength + 0x10);
                    uopt->scanlineStrength = strength;
                    GBS::MADPT_Y_MI_OFFSET::write(strength);
                    GBS::MADPT_UV_MI_OFFSET::write(strength);
                } else {
                    uopt->wantScanlines = 0;
                    uopt->scanlineStrength = 0x50;
                    disableScanlines();
                }
            }
        }
        saveUserPrefs();
    }

    config.barLength = 6;

    if (!uopt->wantScanlines) {
        config.barActiveLength = 0;
    } else {
        uint8_t stepsFromMax = strength / 0x10;
        config.barActiveLength = (stepsFromMax < config.barLength)
            ? (uint8_t)(config.barLength - stepsFromMax)
            : 1;
    }

    return true;
}

/*
bool osdLineFilter(OSDMenuConfig &config)
{
    config.barLength = 2;
    if (config.onChange) {
        uopt->wantVdsLineFilter = config.inc ? 1 : 0;
        GBS::VDS_D_RAM_BYPS::write(!uopt->wantVdsLineFilter);
        saveUserPrefs();
    }
    if (uopt->wantVdsLineFilter == 1) {
        config.barActiveLength = 2;
    } else {
        config.barActiveLength = 0;
    }
    return true;
}
*/

extern int16_t moveXCount, moveYCount;
extern void syncMoveCounters();

namespace {
    void applyAxisStep(int16_t &count, bool inc, void (*onInc)(), void (*onDec)(), OSDMenuConfig &config)
    {
        syncMoveCounters();
        if (config.onChange) {
            if (inc && count < MOVE_LIMIT) {
                onInc();            // the counter changes inside this call
            } else if (!inc && count > -MOVE_LIMIT) {
                onDec();
            }
        }
        int16_t shown = count;
        if (shown > MOVE_LIMIT) shown = MOVE_LIMIT;
        if (shown < -MOVE_LIMIT) shown = -MOVE_LIMIT;
        config.barLength = (uint8_t)(MOVE_LIMIT * 2);
        config.barActiveLength = (uint8_t)(shown + MOVE_LIMIT);
    }

    // A smaller register value means a bigger picture, so the bar grows
    // when the value goes down.
    void scaleBar(uint16_t value, uint16_t minVal, uint16_t maxVal, OSDMenuConfig &config)
    {
        if (value < minVal) value = minVal;
        if (value > maxVal) value = maxVal;
        config.barLength = 64;
        config.barActiveLength = (uint8_t)(((uint32_t)(maxVal - value) * 64) / (maxVal - minVal));
    }

    void moveXInc() { shiftHorizontalRight(); }
    void moveXDec() { shiftHorizontalLeft(); }
    void moveYInc() { shiftVerticalDownIF(); }
    void moveYDec() { shiftVerticalUpIF(); }
}

bool osdMoveX(OSDMenuConfig &config)
{
    applyAxisStep(moveXCount,  config.inc, moveXInc,  moveXDec,  config);
    return true;
}

bool osdMoveY(OSDMenuConfig &config)
{
    applyAxisStep(moveYCount,  config.inc, moveYInc,  moveYDec,  config);
    return true;
}

bool osdScaleY(OSDMenuConfig &config)
{
    if (config.onChange) {
        scaleVertical(2, config.inc);
    }
    scaleBar(GBS::VDS_VSCALE::read(), 128, 1023, config);
    return true;
}

bool osdScaleX(OSDMenuConfig &config)
{
    if (config.onChange) {
        scaleHorizontal(2, config.inc);
    }
    scaleBar(GBS::VDS_HSCALE::read(), 256, 1023, config);
    return true;
}

bool osdExitMenu(OSDMenuConfig &config)
{
    (void)config;
    osdManager.menuOff();
    return false;
}

void initOSD()
{
    osdManager.registerIcon(OSDIcon::BRIGHTNESS, osdBrightness);
    osdManager.registerIcon(OSDIcon::CONTRAST, osdContrast);

    osdManager.registerIcon(OSDIcon::HUE, osdScanlines);

    // consufuing, disabled for now
    // osdManager.registerIcon(OSDIcon::HUE, osdScanlines);
    osdManager.registerIcon(OSDIcon::VOLUME, osdExitMenu); // Volume icon acts as "Exit"
    osdManager.registerIcon(OSDIcon::MOVE_Y, osdMoveY);
    osdManager.registerIcon(OSDIcon::MOVE_X, osdMoveX);
    osdManager.registerIcon(OSDIcon::SCALE_Y, osdScaleY);
    osdManager.registerIcon(OSDIcon::SCALE_X, osdScaleX);
}