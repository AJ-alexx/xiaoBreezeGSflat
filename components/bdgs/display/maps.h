#pragma once

#include "display_model.h"

void mapsBegin();
bool mapsLock(flat::Snapshot& snapshot, const flat::Layout& layout);
void mapsUnlock();
