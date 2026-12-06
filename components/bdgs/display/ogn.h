#pragma once

#include "ogn_model.h"

void ognConfigure(const flat::OgnFavorite* favorites, bool displayEnabled);
void ognRead(flat::OgnPosition* positions, char* status = nullptr, size_t capacity = 0);
bool ognTick(bool networkReady);
