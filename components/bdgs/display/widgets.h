#pragma once

#include "display_model.h"

void widgetsBegin();
bool widgetsLock(flat::Snapshot& snapshot);
void widgetsUnlock();
bool displayWidgetSettings(flat::WidgetSettings& config, bool& enabled);
