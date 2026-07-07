#pragma once
#include "sensor.h"
#include "battery.h"

void webServerInit(SensorData* dataPtr, BatteryData* batPtr);
void webServerHandle();
