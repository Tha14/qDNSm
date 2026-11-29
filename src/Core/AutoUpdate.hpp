#pragma once

#include "AutoUpdatePolicy.hpp"

void AutoUpdate_Start();
void AutoUpdate_Stop();
void AutoUpdate_SetInterval(int days);
bool AutoUpdate_ResetBaseline();
void AutoUpdate_RecordAttempt();
