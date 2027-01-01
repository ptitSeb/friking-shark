//  Friking Shark, a Flying Shark arcade remake.
//  Copyright (C) 2011  Javier Martin Garcia (javiermartingarcia@gmail.com)
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program.  If not, see <http://www.gnu.org/licenses/>.
//

#pragma once

#include <string>
#include <functional>

// The page around the game in the web version, see web/page.js.
// These functions only exist there.

#ifdef __EMSCRIPTEN__

// The game has loaded and can be seen.
void WebPageStarted();
// The page shows its touch controls only while the player can use them.
void WebPageSetPlaying(bool bPlaying);
void WebPageGameEnded();

// The last input came from a finger, not from a mouse or keyboard.
bool WebPageIsTouch();

// Is a finger on the key for this action? The names are those of the player profile's key mappings.
bool WebPageIsActionHeld(const char *pAction);

// The pause key was touched.
void WebPageSetPauseHandler(std::function<void()> fHandler);
// The page isn't visible any more. There may be no more frames before the browser closes it.
void WebPageSetHiddenHandler(std::function<void()> fHandler);

// Players without a keyboard get a text field from the page. Returns false if they have one.
bool WebPageAskText(const std::string &sText,int nMaxLength,std::function<void(const std::string&)> fOnText);
void WebPageCloseText();

// Copy text files from and to the browser's storage. Files that were never saved stay as they are.
void WebPageLoadFile(const char *pKey,const char *pFileName);
void WebPageSaveFile(const char *pKey,const char *pFileName);

#endif
