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

namespace {
    constexpr int8_t POS_LIMIT = 16;
    constexpr uint8_t POS_BAR_LEN = POS_LIMIT * 2;

    int8_t moveXStep = 0;
    int8_t moveYStep = 0;
    int8_t scaleYStep = 0;
    int8_t scaleXStep = 0;

    uint8_t lastPresetId = 0xFF; // 0xFF = not known yet

    void syncStepsWithPreset()
    {
        uint8_t id = GBS::GBS_PRESET_ID::read();
        if (id != lastPresetId) {
            lastPresetId = id;
            moveXStep = 0;
            moveYStep = 0;
            scaleXStep = 0;
            scaleYStep = 0;
        }
    }

    void applyAxisStep(int8_t &step, bool inc, void (*onInc)(), void (*onDec)(), OSDMenuConfig &config)
    {
        syncStepsWithPreset();
        if (config.onChange) {
            if (inc && step < POS_LIMIT) {
                ++step;
                onInc();
            } else if (!inc && step > -POS_LIMIT) {
                --step;
                onDec();
            }
        }
        config.barLength = POS_BAR_LEN;
        config.barActiveLength = (uint8_t)(step + POS_LIMIT);
    }

    void moveXInc() { shiftHorizontalRight(); }
    void moveXDec() { shiftHorizontalLeft(); }
    void moveYInc() { shiftVerticalDownIF(); }
    void moveYDec() { shiftVerticalUpIF(); }
    void scaleYInc() { scaleVertical(2, true); }
    void scaleYDec() { scaleVertical(2, false); }
    void scaleXInc() { scaleHorizontal(2, true); }
    void scaleXDec() { scaleHorizontal(2, false); }
}

bool osdMoveX(OSDMenuConfig &config)
{
    applyAxisStep(moveXStep, config.inc, moveXInc, moveXDec, config);
    return true;
}

bool osdMoveY(OSDMenuConfig &config)
{
    applyAxisStep(moveYStep, config.inc, moveYInc, moveYDec, config);
    return true;
}

bool osdScaleY(OSDMenuConfig &config)
{
    applyAxisStep(scaleYStep, config.inc, scaleYInc, scaleYDec, config);
    return true;
}

bool osdScaleX(OSDMenuConfig &config)
{
    applyAxisStep(scaleXStep, config.inc, scaleXInc, scaleXDec, config);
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