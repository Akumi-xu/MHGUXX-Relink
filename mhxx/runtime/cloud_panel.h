// MHXX cloud saves (desktop panel). The Rust library mhxx_cloud does the WebDAV, ZIP and save validation work.
#pragma once
#include <string>
void cloud_open(const std::string &system);
bool cloud_visible();
void cloud_hide();
void cloud_draw(bool back);
