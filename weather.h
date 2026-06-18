#pragma once
// ============================================================
//  WEATHER / NETWORK FUNCTIONS
// ============================================================
#include "globals.h"

void fetchOnlineWeather();
String getWeatherDesc(int code);
void timeavailable(struct timeval* t);
