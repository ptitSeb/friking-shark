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


// GameEngine.cpp : Defines the class behaviors for the application.
//

#include "./stdafx.h"
#include "VectorLib.h"
#include "GameEngine.h"
#include "GameGUI.h"
#include "InterfaceLeakAPI.h"
#ifdef USE_SDL2
#include <SDL2/SDL.h>
#ifndef __EMSCRIPTEN__
#include <SDL2/SDL_ttf.h>
#endif
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef AMIGAOS4
static const char* __attribute__((used)) stackcookie = "$STACK: 1000000";
#endif

CGameEngineApp theApp;

DECLARE_CUSTOM_WRAPPER1(CGameGUIManagerWrapper,IGameGUIManager,m_piInterface)

string g_sRootFolder;
string g_sExecutableFolder;
string g_sInitialConfigFile;

CGameEngineApp::CGameEngineApp()
{
}

// They live from StartGame() to EndGame(). Releasing the last reference deletes the system manager.
static ISystemManager *g_piSystemManager=NULL;
static CSystemLoaderHelper *g_pSystemLoader=NULL;
static ISystem *g_piGameSystem=NULL;
static CGameGUIManagerWrapper g_GUIManager;

static bool StartGame()
{
	CConfigFile             configFile;

	g_piSystemManager=GetSystemManager();
	ISystemManagerPathControl *piPathControl=QI(ISystemManagerPathControl,g_piSystemManager);
	if(piPathControl)
	{
		// Add executable folder as library path
		piPathControl->AddLibraryPath(AppendPathSeparator(g_sExecutableFolder));
		
		// Add working folder as library path
		std::string sCurrentPath=AppendPathSeparator(GetWorkingFolder());
		piPathControl->AddLibraryPath(sCurrentPath);
	}
	REL(piPathControl);

	if(g_sRootFolder!="")
	{
		RTTRACE("CGameEngineApp::Run -> Setting root folder to %s",g_sRootFolder.c_str());
		if(!SetWorkingFolder(g_sRootFolder))
		{
			RTTRACE("CGameEngineApp::Run -> Error setting root folder to %s",g_sRootFolder.c_str());
		}
	}
	if(!configFile.Open(g_sInitialConfigFile))
	{
		RTTRACE("CGameEngineApp::Run -> Failed to open configuration file %s",g_sInitialConfigFile.c_str());
		return false;
	}

	g_pSystemLoader=new CSystemLoaderHelper;
	g_piGameSystem=g_pSystemLoader->LoadSystem(configFile.GetRoot(),"GameGUI");
	if(!g_piGameSystem)
	{
		RTTRACE("CGameEngineApp::Run -> Failed to create GameGUI system");
		return false;
	}
	g_GUIManager.Attach("GameGUI","GUIManager");
	return g_GUIManager.m_piInterface!=NULL;
}

static void EndGame()
{
	g_GUIManager.Detach();
	if(g_piGameSystem){g_piGameSystem->Destroy();}
	REL(g_piGameSystem);
	delete g_pSystemLoader;
	g_pSystemLoader=NULL;

	if(g_piSystemManager->DebugGetRegisteredObjectCount())
	{
		RTTRACE("CGameEngineApp::Run() -> %d leaked objects!!!!",g_piSystemManager->DebugGetRegisteredObjectCount());
		std::map<ISystemObject *,std::string>  mObjects;
		std::map<ISystemObject *,std::string>::iterator i;
		g_piSystemManager->DebugGetRegisteredObjects(&mObjects);
		for(i=mObjects.begin();i!=mObjects.end();i++)
		{
			RTTRACE("CGameEngineApp::Run() -> Leaked object: %s",i->second.c_str());
		}
	} 
	REL(g_piSystemManager);
}

#ifdef __EMSCRIPTEN__
static void ProcessFrame()
{
	if(g_GUIManager.m_piInterface->ProcessFrame()){return;}
	emscripten_cancel_main_loop();
	EndGame();
	if(BenchmarkIsActive()){BenchmarkPrintResults();}
	WebPageGameEnded();
}

void CGameEngineApp::Run()
{
	if(!StartGame()){abort();}
	emscripten_set_main_loop(ProcessFrame,0,0);
}
#else
void CGameEngineApp::Run()
{
	if(StartGame()){g_GUIManager.m_piInterface->EnterGUILoop();}
	EndGame();
}
#endif

void CGameEngineApp::InterpretCommandLine(std::string sExecutableFolder,std::vector<std::string> &vParams)
{
#ifdef __EMSCRIPTEN__
	g_sRootFolder="/Resources";
#elif defined(AMIGAOS4)
	g_sRootFolder = "PROGDIR:Resources";
#else
	g_sRootFolder=AppendPathSeparator(sExecutableFolder)+".." PATH_SEPARATOR ".." PATH_SEPARATOR "Resources";
#endif
#ifdef PANDORA
	g_sInitialConfigFile="Scripts" PATH_SEPARATOR "GameGUI_LR.cfg";
#else
	g_sInitialConfigFile="Scripts" PATH_SEPARATOR "GameGUI.cfg";
#endif
	g_sExecutableFolder=sExecutableFolder;
	
	if(BenchmarkInterpretCommandLine(vParams) && vParams.size()==1){return;}

	// Si se ejecuta con un solo parametro y sin opciones presuponemos que es la forma abreviada
	// es decir GameEngine <Modulo>, por ejemplo GameEngine ScenarioEditor
	if(vParams.size()==1 && vParams[0].at(0)!='-')
	{
		g_sInitialConfigFile=vParams[0]+PATH_SEPARATOR+vParams[0]+".cfg";
	}
	else
	{
		for(unsigned int x=0;x<vParams.size();x++)
		{
			const char *pParam=vParams[x].c_str();
			if(pParam[0]=='-')
			{
				if(strcmp(pParam,"-folder")==0 && (x+1)<vParams.size())
				{
					const char *pFolder=vParams[x+1].c_str();
					g_sRootFolder=pFolder;
					x++;
				}
				else if(strcmp(pParam,"-config")==0 && (x+1)<vParams.size())
				{
					const char *pFileName=vParams[x+1].c_str();
					g_sInitialConfigFile=pFileName;
					x++;
				}
			}
		}
	}
}

#ifdef WIN32
#include <shellapi.h>

int WINAPI WinMain(HINSTANCE hInstance,HINSTANCE hPrevInstance,LPSTR lpCmdLine,int nCmdShow)
{
 // InitMonitorization();
   _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF|_CRTDBG_LEAK_CHECK_DF);
  
	char szExecutableFullPath[MAX_PATH]={0};
	GetModuleFileName(NULL,szExecutableFullPath,sizeof(szExecutableFullPath));
	std::string sFolder=GetFileFolder(szExecutableFullPath);
	
	wchar_t *pWCommand=GetCommandLineW();

	int nArgs=0;
	wchar_t **ppArgs=NULL;
	ppArgs=CommandLineToArgvW(pWCommand,&nArgs);
	std::vector<std::string> vParams;
	for(int x=1;x<nArgs;x++)
	{
		char pTemp[1024]={0};
		WideCharToMultiByte(CP_ACP,0,ppArgs[x],wcslen(ppArgs[x]),pTemp,1024,NULL,NULL);
		vParams.push_back(pTemp);
	}
	theApp.InterpretCommandLine(sFolder,vParams);
	theApp.Run();
 // DumpMonitorizationLeaks();
 // EndMonitorization();
  	return 0;
}
#else
int main(int argc, char *argv[])
{
#ifdef USE_SDL2
	if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS)!=0)
	{
		printf("Error initializing SDL2, aborting!\n");
		return -1;
	}
#ifndef __EMSCRIPTEN__
	if(TTF_Init()==-1)
	{
		printf("Error initializing SDL2_ttf, aborting!\n");
		return -1;
	}
#endif
#endif
	std::string sFolder=GetFileFolder(argv[0]);
	std::vector<std::string> vParams;
	for(int x=1;x<argc;x++)
	{
		vParams.push_back(argv[x]);
	}
	theApp.InterpretCommandLine(sFolder,vParams);
	theApp.Run();
#ifndef __EMSCRIPTEN__
	if(BenchmarkIsActive()){BenchmarkPrintResults();}
#ifdef USE_SDL2
	TTF_Quit();
	SDL_Quit();
#endif
#endif
	return 0;
}
#endif
