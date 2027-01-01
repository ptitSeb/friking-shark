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

#include "./stdafx.h"
#include "WebPage.h"

#ifdef __EMSCRIPTEN__

#include <stdlib.h>
#include <string.h>
#include <emscripten.h>

// Bit numbers: keep in sync with web/touch.js
static const char *g_pActions[]={"MoveForward","MoveBackward","MoveLeft","MoveRight","FireBullets","FireBomb"};
static const unsigned int ACTION_COUNT=sizeof(g_pActions)/sizeof(g_pActions[0]);
static const unsigned int PAUSE_BUTTON=1<<ACTION_COUNT;

static unsigned int g_nButtons=0;
static bool g_bTouch=false;
static std::function<void()> g_fPauseHandler;
static std::function<void()> g_fHiddenHandler;
static std::function<void(const std::string&)> g_fTextHandler;

void WebPageStarted(){EM_ASM({Module.page.started();});}
void WebPageGameEnded(){EM_ASM({Module.page.gameEnded();});}

void WebPageSetPlaying(bool bPlaying)
{
	static bool bWasPlaying=false;
	if(bPlaying==bWasPlaying){return;}
	bWasPlaying=bPlaying;
	EM_ASM({Module.page.setPlaying(!!$0);},bPlaying);
}

bool WebPageIsTouch(){return g_bTouch;}

bool WebPageIsActionHeld(const char *pAction)
{
	if(g_nButtons==0){return false;}
	for(unsigned int x=0;x<ACTION_COUNT;x++)
	{
		if((g_nButtons&(1<<x)) && strcmp(g_pActions[x],pAction)==0){return true;}
	}
	return false;
}

void WebPageSetPauseHandler(std::function<void()> fHandler){g_fPauseHandler=fHandler;}
void WebPageSetHiddenHandler(std::function<void()> fHandler){g_fHiddenHandler=fHandler;}

bool WebPageAskText(const std::string &sText,int nMaxLength,std::function<void(const std::string&)> fOnText)
{
	if(!EM_ASM_INT({return Module.page.askText(UTF8ToString($0),$1);},sText.c_str(),nMaxLength)){return false;}
	g_fTextHandler=fOnText;
	return true;
}

void WebPageCloseText()
{
	if(!g_fTextHandler){return;}
	g_fTextHandler=NULL;
	EM_ASM({Module.page.closeText();});
}

void WebPageLoadFile(const char *pKey,const char *pFileName)
{
	EM_ASM({
		const text=Module.page.readStorage(UTF8ToString($0));
		if(text){FS.writeFile(UTF8ToString($1),text);}
	},pKey,pFileName);
}

void WebPageSaveFile(const char *pKey,const char *pFileName)
{
	EM_ASM({
		Module.page.writeStorage(UTF8ToString($0),FS.readFile(UTF8ToString($1),{encoding:'utf8'}));
	},pKey,pFileName);
}

// What the page calls

extern "C"
{
	EMSCRIPTEN_KEEPALIVE void WebSetTouch(int nTouch){g_bTouch=(nTouch!=0);}

	EMSCRIPTEN_KEEPALIVE void WebTouch(unsigned int nButtons)
	{
		bool bPause=(nButtons&~g_nButtons&PAUSE_BUTTON)!=0;
		g_nButtons=nButtons;
		if(bPause && g_fPauseHandler){g_fPauseHandler();}
	}

	EMSCRIPTEN_KEEPALIVE void WebPageHidden()
	{
		g_nButtons=0;
		if(g_fHiddenHandler){g_fHiddenHandler();}
	}

	EMSCRIPTEN_KEEPALIVE void WebSetText(const char *pText)
	{
		std::function<void(const std::string&)> fHandler;
		fHandler.swap(g_fTextHandler);
		if(fHandler){fHandler(pText);}
	}
}

#endif
