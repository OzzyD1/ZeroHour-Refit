/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 ZeroHour-Refit contributors
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// InstallLocator.h
// ZeroHour-Refit @feature Find the game data without relying on the registry.
//
// Zero Hour also loads the .big archives of the base Generals game. Retail found
// them through a registry key that the installer wrote, which is often missing or
// wrong after an EA app or Steam install. This module finds them another way and
// also serves the other values the game used to read from the registry from a
// plain text file, zh.ini. It never writes to the registry.

#pragma once

#include "Common/AsciiString.h"

// Set to 0 to restore the retail behaviour (registry only).
#ifndef RTS_INSTALL_LOCATOR
#define RTS_INSTALL_LOCATOR 1
#endif

namespace InstallLocator
{
	// Folder holding the base Generals .big files, with a trailing backslash.
	// Empty when none is needed (they sit next to Zero Hour) or none was found.
	// The search runs once and the result is cached.
	AsciiString getGeneralsPath();

	// Reads a value from the [ZeroHour] section of zh.ini. Returns FALSE when the
	// key is missing or empty, so the caller can fall back to the registry.
	Bool getIniString(const char *key, AsciiString &val);
	Bool getIniUnsignedInt(const char *key, UnsignedInt &val);

	// Guesses the install language from the <Language>ZH.big archive in the game
	// folder, for example EnglishZH.big gives "english".
	Bool detectLanguage(AsciiString &val);
}
