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

// InstallLocator.cpp
// ZeroHour-Refit @feature Find the game data without relying on the registry.
//
// The base Generals folder is searched for in this order, and the first folder
// that holds INI.big wins:
//   1. Command line: -generalsPath "<folder>"
//   2. zh.ini, key GeneralsPath (next to the exe, then %LOCALAPPDATA%\ZeroHour-Refit)
//   3. Folders near the game: the parent folder, and folders with a matching name
//      next to the game folder, next to its parent, or inside it
//   4. Steam libraries listed in libraryfolders.vdf
//   5. Default EA app and Origin folders under Program Files
//   6. The original registry key, read only
//   7. A folder picker, whose result is saved to zh.ini
//
// Nothing here writes to the registry.

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/InstallLocator.h"
#include "Common/GlobalData.h"

#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

// The VC6 Windows headers predate these two.
#ifndef BIF_NEWDIALOGSTYLE
#define BIF_NEWDIALOGSTYLE 0x0040
#endif
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

// Plain read-only registry lookup, defined in registry.cpp.
Bool getStringFromRegistry(HKEY root, AsciiString path, AsciiString key, AsciiString& val);

namespace
{

const char *const IniSection = "ZeroHour";
const char *const IniFileName = "zh.ini";
const char *const UserIniFolder = "ZeroHour-Refit";

// Base Generals ships INI.big; Zero Hour ships INIZH.big instead.
const char *const GeneralsMarkerFile = "INI.big";

// Only folders whose name contains one of these words are searched, so a scan of a
// Steam library or of Program Files does not look inside every installed program.
const char *const FolderNameHints[] = { "generals", "command", "c&c" };

void addTrailingSeparator(AsciiString &path)
{
	if (path.isNotEmpty() && !path.endsWith("\\") && !path.endsWith("/"))
		path.concat('\\');
}

// Turns forward slashes into backslashes. Steam stores paths with forward slashes.
AsciiString toBackslashes(const AsciiString &path)
{
	std::string s = path.str();
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] == '/')
			s[i] = '\\';
	}
	return AsciiString(s.c_str());
}

Bool fileExists(const AsciiString &path)
{
	const DWORD attributes = ::GetFileAttributesA(path.str());
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// Absolute path with a trailing backslash, with any ".." resolved.
AsciiString getFullPath(const AsciiString &path)
{
	char buffer[_MAX_PATH];
	const DWORD len = ::GetFullPathNameA(path.str(), ARRAY_SIZE(buffer), buffer, nullptr);
	AsciiString result = (len == 0 || len >= ARRAY_SIZE(buffer)) ? path : AsciiString(buffer);
	addTrailingSeparator(result);
	return result;
}

AsciiString getWorkingDirectory()
{
	char buffer[_MAX_PATH];
	const DWORD len = ::GetCurrentDirectoryA(ARRAY_SIZE(buffer), buffer);
	if (len == 0 || len >= ARRAY_SIZE(buffer))
		return AsciiString::TheEmptyString;
	return getFullPath(AsciiString(buffer));
}

AsciiString getExeDirectory()
{
	char buffer[_MAX_PATH];
	const DWORD len = ::GetModuleFileNameA(nullptr, buffer, ARRAY_SIZE(buffer));
	if (len == 0 || len >= ARRAY_SIZE(buffer))
		return AsciiString::TheEmptyString;
	char *lastSeparator = strrchr(buffer, '\\');
	if (lastSeparator == nullptr)
		return AsciiString::TheEmptyString;
	lastSeparator[1] = '\0';
	return AsciiString(buffer);
}

AsciiString getEnvironmentVariable(const char *name)
{
	char buffer[_MAX_PATH];
	const DWORD len = ::GetEnvironmentVariableA(name, buffer, ARRAY_SIZE(buffer));
	if (len == 0 || len >= ARRAY_SIZE(buffer))
		return AsciiString::TheEmptyString;
	return AsciiString(buffer);
}

AsciiString getUserIniPath()
{
	// %LOCALAPPDATA% is set on every Windows version the game supports. It is read
	// from the environment because SHGetFolderPath is missing from the VC6 headers.
	AsciiString path = getEnvironmentVariable("LOCALAPPDATA");
	if (path.isEmpty())
		return AsciiString::TheEmptyString;
	addTrailingSeparator(path);
	path.concat(UserIniFolder);
	path.concat('\\');
	path.concat(IniFileName);
	return path;
}

// zh.ini files in the order they are read. The one next to the exe wins.
std::vector<AsciiString> getIniPaths()
{
	std::vector<AsciiString> paths;
	AsciiString exeIni = getExeDirectory();
	if (exeIni.isNotEmpty())
	{
		exeIni.concat(IniFileName);
		paths.push_back(exeIni);
	}
	AsciiString userIni = getUserIniPath();
	if (userIni.isNotEmpty())
		paths.push_back(userIni);
	return paths;
}

Bool nameHasHint(const char *name)
{
	AsciiString lower = name;
	lower.toLower();
	for (size_t i = 0; i < ARRAY_SIZE(FolderNameHints); ++i)
	{
		if (strstr(lower.str(), FolderNameHints[i]) != nullptr)
			return TRUE;
	}
	return FALSE;
}

// The folder Zero Hour loads its own data from (the working directory).
const AsciiString &getGameDirectory()
{
	static const AsciiString gameDirectory = getWorkingDirectory();
	return gameDirectory;
}

// TRUE when the folder holds the base Generals data. The Zero Hour folder itself
// never counts: its archives are loaded already.
Bool isGeneralsDirectory(const AsciiString &dir)
{
	if (dir.isEmpty())
		return FALSE;

	const AsciiString fullDir = getFullPath(dir);
	if (fullDir.compareNoCase(getGameDirectory()) == 0)
		return FALSE;

	AsciiString marker = fullDir;
	marker.concat(GeneralsMarkerFile);
	return fileExists(marker);
}

Bool acceptCandidate(const AsciiString &dir, const char *source, AsciiString &result)
{
	if (!isGeneralsDirectory(dir))
		return FALSE;

	result = getFullPath(dir);
	DEBUG_LOG(("InstallLocator - found Generals data in '%s' (%s)", result.str(), source));
	return TRUE;
}

// Checks the sub-folders of 'parent'. With 'depth' 2 it also checks the sub-folders
// of each matching sub-folder, which covers layouts like
// "EA Games\Command and Conquer The Ultimate Collection\Command and Conquer Generals".
Bool searchSubfolders(const AsciiString &parent, Int depth, Bool useNameHints, const char *source, AsciiString &result)
{
	if (parent.isEmpty() || depth <= 0)
		return FALSE;

	AsciiString base = parent;
	addTrailingSeparator(base);
	AsciiString pattern = base;
	pattern.concat('*');

	WIN32_FIND_DATAA findData;
	HANDLE handle = ::FindFirstFileA(pattern.str(), &findData);
	if (handle == INVALID_HANDLE_VALUE)
		return FALSE;

	Bool found = FALSE;
	do
	{
		if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			continue;
		if (findData.cFileName[0] == '.')
			continue;
		if (useNameHints && !nameHasHint(findData.cFileName))
			continue;

		AsciiString child = base;
		child.concat(findData.cFileName);
		child.concat('\\');

		if (acceptCandidate(child, source, result)
			|| searchSubfolders(child, depth - 1, FALSE, source, result))
		{
			found = TRUE;
		}
	}
	while (!found && ::FindNextFileA(handle, &findData));

	::FindClose(handle);
	return found;
}

// 1. -generalsPath "<folder>" on the command line.
Bool findFromCommandLine(AsciiString &result)
{
	for (int i = 1; i + 1 < __argc; ++i)
	{
		if (stricmp(__argv[i], "-generalsPath") != 0)
			continue;

		AsciiString dir = __argv[i + 1];
		addTrailingSeparator(dir);
		if (acceptCandidate(dir, "command line", result))
			return TRUE;

		DEBUG_LOG(("InstallLocator - -generalsPath '%s' has no %s, ignoring it", dir.str(), GeneralsMarkerFile));
	}
	return FALSE;
}

// 2. GeneralsPath in zh.ini.
Bool findFromIni(AsciiString &result)
{
	AsciiString dir;
	if (!InstallLocator::getIniString("GeneralsPath", dir))
		return FALSE;

	dir = toBackslashes(dir);
	addTrailingSeparator(dir);
	if (acceptCandidate(dir, "zh.ini", result))
		return TRUE;

	DEBUG_LOG(("InstallLocator - zh.ini GeneralsPath '%s' has no %s, ignoring it", dir.str(), GeneralsMarkerFile));
	return FALSE;
}

// 3. Folders near the game folder.
Bool findNearGame(AsciiString &result)
{
	std::vector<AsciiString> bases;
	bases.push_back(getGameDirectory());
	const AsciiString exeDir = getExeDirectory();
	if (exeDir.isNotEmpty() && getFullPath(exeDir).compareNoCase(getGameDirectory()) != 0)
		bases.push_back(getFullPath(exeDir));

	for (size_t i = 0; i < bases.size(); ++i)
	{
		const AsciiString &base = bases[i];
		if (base.isEmpty())
			continue;

		AsciiString parent = base;
		parent.concat("..\\");
		parent = getFullPath(parent);
		AsciiString grandparent = parent;
		grandparent.concat("..\\");
		grandparent = getFullPath(grandparent);

		// Zero Hour installed inside the Generals folder (Origin and some CD installs).
		if (acceptCandidate(parent, "parent folder", result))
			return TRUE;
		// Generals in a sub-folder of the Zero Hour folder.
		if (searchSubfolders(base, 1, TRUE, "inside game folder", result))
			return TRUE;
		// Both games side by side (EA app, Steam, The Ultimate Collection).
		if (searchSubfolders(parent, 2, TRUE, "next to game folder", result))
			return TRUE;
		// Zero Hour one level deeper than Generals.
		if (grandparent.compareNoCase(parent) != 0
			&& searchSubfolders(grandparent, 2, TRUE, "next to parent folder", result))
			return TRUE;
	}
	return FALSE;
}

// Reads every quoted string from a Valve KeyValues (.vdf) file, unescaping \\ and \".
std::vector<std::string> readVdfTokens(const AsciiString &path)
{
	std::vector<std::string> tokens;

	FILE *file = fopen(path.str(), "rb");
	if (file == nullptr)
		return tokens;

	std::string text;
	char buffer[4096];
	size_t count;
	while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
		text.append(buffer, count);
	fclose(file);

	for (size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] != '"')
			continue;

		std::string token;
		for (++i; i < text.size() && text[i] != '"'; ++i)
		{
			if (text[i] == '\\' && i + 1 < text.size())
				++i;
			token += text[i];
		}
		tokens.push_back(token);
	}
	return tokens;
}

// 4. Steam libraries.
Bool findInSteam(AsciiString &result)
{
	std::vector<AsciiString> steamRoots;
	AsciiString value;
	if (getStringFromRegistry(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", value))
		steamRoots.push_back(value);
	value.clear();
	if (getStringFromRegistry(HKEY_LOCAL_MACHINE, "SOFTWARE\\Valve\\Steam", "InstallPath", value))
		steamRoots.push_back(value);
	const char *const programFilesVars[] = { "ProgramFiles(x86)", "ProgramFiles", "ProgramW6432" };
	for (size_t v = 0; v < ARRAY_SIZE(programFilesVars); ++v)
	{
		value = getEnvironmentVariable(programFilesVars[v]);
		if (value.isNotEmpty())
		{
			value.concat("\\Steam");
			steamRoots.push_back(value);
		}
	}

	std::vector<AsciiString> libraries;
	for (size_t r = 0; r < steamRoots.size(); ++r)
	{
		AsciiString root = toBackslashes(steamRoots[r]);
		addTrailingSeparator(root);
		libraries.push_back(root);

		AsciiString vdf = root;
		vdf.concat("steamapps\\libraryfolders.vdf");
		const std::vector<std::string> tokens = readVdfTokens(vdf);
		for (size_t t = 0; t + 1 < tokens.size(); ++t)
		{
			if (stricmp(tokens[t].c_str(), "path") == 0)
			{
				AsciiString library = toBackslashes(AsciiString(tokens[t + 1].c_str()));
				addTrailingSeparator(library);
				libraries.push_back(library);
			}
		}
	}

	for (size_t l = 0; l < libraries.size(); ++l)
	{
		AsciiString common = libraries[l];
		common.concat("steamapps\\common\\");
		if (searchSubfolders(common, 2, TRUE, "Steam library", result))
			return TRUE;
	}
	return FALSE;
}

// 5. Default EA app and Origin folders.
Bool findInEaFolders(AsciiString &result)
{
	const char *const programFilesVars[] = { "ProgramFiles(x86)", "ProgramFiles", "ProgramW6432" };
	const char *const publisherFolders[] = { "\\EA Games\\", "\\Origin Games\\", "\\Electronic Arts\\" };

	for (size_t i = 0; i < ARRAY_SIZE(programFilesVars); ++i)
	{
		const AsciiString programFiles = getEnvironmentVariable(programFilesVars[i]);
		if (programFiles.isEmpty())
			continue;

		for (size_t j = 0; j < ARRAY_SIZE(publisherFolders); ++j)
		{
			AsciiString dir = programFiles;
			dir.concat(publisherFolders[j]);
			if (searchSubfolders(dir, 2, TRUE, "EA app folder", result))
				return TRUE;
		}
	}
	return FALSE;
}

// 6. The original registry key, read only.
Bool findInRegistry(AsciiString &result)
{
	const char *const keyPath = "SOFTWARE\\Electronic Arts\\EA Games\\Generals";
	const HKEY roots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };

	for (size_t i = 0; i < ARRAY_SIZE(roots); ++i)
	{
		AsciiString dir;
		if (getStringFromRegistry(roots[i], keyPath, "InstallPath", dir) && dir.isNotEmpty())
		{
			addTrailingSeparator(dir);
			if (acceptCandidate(dir, "registry", result))
				return TRUE;
		}
	}
	return FALSE;
}

void saveGeneralsPath(const AsciiString &dir)
{
	const std::vector<AsciiString> iniPaths = getIniPaths();
	for (size_t i = 0; i < iniPaths.size(); ++i)
	{
		// The folder next to the exe is read-only under Program Files, so fall back
		// to the per-user file. Create its folder first.
		if (i > 0)
		{
			std::string folder = iniPaths[i].str();
			const size_t lastSeparator = folder.find_last_of('\\');
			if (lastSeparator != std::string::npos)
				::CreateDirectoryA(folder.substr(0, lastSeparator).c_str(), nullptr);
		}

		if (::WritePrivateProfileStringA(IniSection, "GeneralsPath", dir.str(), iniPaths[i].str()))
		{
			DEBUG_LOG(("InstallLocator - saved GeneralsPath to '%s'", iniPaths[i].str()));
			return;
		}
	}
	DEBUG_LOG(("InstallLocator - could not save GeneralsPath to any zh.ini"));
}

// 7. Ask the player.
Bool askForFolder(AsciiString &result)
{
	// Never block automated runs such as the replay checks.
	if (TheGlobalData == nullptr || TheGlobalData->m_headless)
		return FALSE;

	// The game window, if any. Not ApplicationHWnd, so the tools that link this
	// library do not need to define it.
	const HWND owner = ::GetActiveWindow();
	const char *const caption = "Command & Conquer Generals Zero Hour";
	if (::MessageBoxA(owner,
		"Zero Hour also needs the data of the original Command & Conquer Generals, but it could not be found.\n\n"
		"Click OK and select the Generals install folder (the one that contains INI.big).\n"
		"Your choice is saved to zh.ini.",
		caption, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
	{
		return FALSE;
	}

	// The new-style folder dialog needs COM on this thread. CoInitialize sets up the
	// single-threaded apartment the dialog wants (CoInitializeEx is missing from the VC6 headers).
	const HRESULT comResult = ::CoInitialize(nullptr);

	Bool found = FALSE;
	for (;;)
	{
		BROWSEINFOA browseInfo;
		memset(&browseInfo, 0, sizeof(browseInfo));
		browseInfo.hwndOwner = owner;
		browseInfo.lpszTitle = "Select the Command & Conquer Generals folder (it contains INI.big)";
		browseInfo.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

		LPITEMIDLIST itemList = ::SHBrowseForFolderA(&browseInfo);
		if (itemList == nullptr)
			break; // cancelled

		char path[_MAX_PATH];
		const BOOL gotPath = ::SHGetPathFromIDListA(itemList, path);
		::CoTaskMemFree(itemList);

		if (gotPath)
		{
			AsciiString dir = path;
			addTrailingSeparator(dir);
			if (acceptCandidate(dir, "folder picker", result))
			{
				saveGeneralsPath(result);
				found = TRUE;
				break;
			}
		}

		if (::MessageBoxA(owner,
			"That folder does not contain INI.big, so it is not a Command & Conquer Generals install.",
			caption, MB_RETRYCANCEL | MB_ICONWARNING) != IDRETRY)
		{
			break;
		}
	}

	if (SUCCEEDED(comResult))
		::CoUninitialize();

	return found;
}

AsciiString findGeneralsPath()
{
	AsciiString result;
	if (findFromCommandLine(result)
		|| findFromIni(result)
		|| findNearGame(result)
		|| findInSteam(result)
		|| findInEaFolders(result)
		|| findInRegistry(result))
	{
		return result;
	}

	// Some installs keep the base Generals archives in the Zero Hour folder itself.
	// Those are loaded already, so there is nothing to ask for.
	AsciiString localMarker = getGameDirectory();
	localMarker.concat(GeneralsMarkerFile);
	if (fileExists(localMarker))
	{
		DEBUG_LOG(("InstallLocator - Generals data sits in the game folder, no extra folder needed"));
		return AsciiString::TheEmptyString;
	}

	if (askForFolder(result))
		return result;

	DEBUG_LOG(("InstallLocator - Generals data not found"));
	return AsciiString::TheEmptyString;
}

} // namespace

namespace InstallLocator
{

AsciiString getGeneralsPath()
{
	// NOTE: static causes a memory leak, but we have to keep it because the value is cached.
	static Bool searched = FALSE;
	static AsciiString generalsPath;
	if (!searched)
	{
		searched = TRUE;
		generalsPath = findGeneralsPath();
	}
	return generalsPath;
}

Bool getIniString(const char *key, AsciiString &val)
{
	const std::vector<AsciiString> iniPaths = getIniPaths();
	for (size_t i = 0; i < iniPaths.size(); ++i)
	{
		char buffer[_MAX_PATH];
		::GetPrivateProfileStringA(IniSection, key, "", buffer, ARRAY_SIZE(buffer), iniPaths[i].str());
		if (buffer[0] != '\0')
		{
			val = buffer;
			return TRUE;
		}
	}
	return FALSE;
}

Bool getIniUnsignedInt(const char *key, UnsignedInt &val)
{
	AsciiString text;
	if (!getIniString(key, text))
		return FALSE;

	char *end = nullptr;
	const unsigned long number = strtoul(text.str(), &end, 0);
	if (end == text.str())
		return FALSE;

	val = (UnsignedInt)number;
	return TRUE;
}

Bool detectLanguage(AsciiString &val)
{
	// The languages Zero Hour shipped in, as the registry spells them.
	const char *const languages[] = {
		"english", "german", "french", "spanish", "italian", "korean", "chinese", "brazilian", "polish"
	};

	for (size_t i = 0; i < ARRAY_SIZE(languages); ++i)
	{
		AsciiString archive = getGameDirectory();
		archive.concat(languages[i]);
		archive.concat("ZH.big");
		if (fileExists(archive))
		{
			val = languages[i];
			DEBUG_LOG(("InstallLocator - detected language '%s' from %s", val.str(), archive.str()));
			return TRUE;
		}
	}
	return FALSE;
}

} // namespace InstallLocator
