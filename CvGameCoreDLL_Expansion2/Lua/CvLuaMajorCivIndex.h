#pragma once
#ifndef CVLUAMAJORCIVINDEX_H
#define CVLUAMAJORCIVINDEX_H

// Many DLL functions take the index of a major civ and hand it to code that indexes an array sized for the major civs,
// or read m_pab... arrays that stop at MAX_MAJOR_CIVS. Lua can pass any number (a city state's ID, the barbarians' ID,
// NO_PLAYER), so the bindings that reach such a function check the index first with this function. It returns true
// inside [0, MAX_MAJOR_CIVS). Otherwise the binding makes no call and returns what the function returns for a major it
// has no record of; the first refusals are logged to CustomMods.log with the binding's name, the index and the Lua
// caller's position, to find the script that made the call. Defined in CvLuaPlayer.cpp.
bool CvLuaIsMajorCivIndex(lua_State* L, PlayerTypes eMajor, const char* szClass, const char* szFunction);

#endif // CVLUAMAJORCIVINDEX_H