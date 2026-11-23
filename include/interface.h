#ifndef __INTERFACE_H
#define __INTERFACE_H

#include <cstdint>
#include <vector>

/***************************************************************************************
** Function name: _setup_gpio()
** Location: main.cpp
** Description:   initial setup for the device
***************************************************************************************/
void _setup_gpio();

/***************************************************************************************
** Function name: _post_setup_gpio()
** Location: main.cpp
** Description:   second stage gpio setup to make a few functions work
***************************************************************************************/
void _post_setup_gpio();

/***************************************************************************************
** Function name: getBattery()
** location: display.cpp
** Description:   Delivers the battery value from 1-100
***************************************************************************************/
int getBattery();

/*********************************************************************
** Function: setBrightness
** location: settings.cpp
** set brightness value
**********************************************************************/
void _setBrightness(uint8_t brightval);

/*********************************************************************
** Function: InputHandler
** Handles the variables PrevPress, NextPress, SelPress, AnyKeyPress and EscPress
**********************************************************************/
void InputHandler(void);

/*********************************************************************
** Function: powerOff
** location: mykeyboard.cpp
** Turns off the device (or try to)
**********************************************************************/
void powerOff();

#if defined(HAS_TOUCH_SLEEP)
// Deep sleep with a board-qualified touch wake source. Returns false if busy
// or unable to arm safely; successful sleep restarts through the bootloader.
bool sleepForTouch();
#endif

#if defined(LARGE_TOUCH_HOME) && defined(ANALOG_BAT_PIN)
#include "battery_status.h"
LauncherBatteryStatus getBatteryStatus();
#endif

/*********************************************************************
** Function: reboot
** location: mykeyboard.cpp
** Reboots the device
**********************************************************************/
void reboot();

/*********************************************************************
** Function: checkReboot
** location: mykeyboard.cpp
** Btn logic to tornoff the device (name is odd btw)
**********************************************************************/
void checkReboot();

/*********************************************************************
** Function: touchHeatMap
** Location: utils.cpp
** Touchscreen Mapping, include this function after reading the touchPoint
**********************************************************************/
void touchHeatMap(struct LTouchPoint t);

#include <globals.h>
#endif
