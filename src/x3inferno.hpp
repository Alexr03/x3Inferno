// What x3inferno.cpp and menu.cpp share.
#pragma once

#include <windows.h>

// The settings file, x3inferno.ini beside the DLL. Both sides read it; the menu writes it.
const wchar_t* x3inferno_ini();

// Starts the in-game menu on a thread of its own.
void x3inferno_menu(HINSTANCE self);
