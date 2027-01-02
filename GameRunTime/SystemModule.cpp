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
#include "GameRunTimeLib.h"
#include "SystemModule.h"
#ifdef STATIC_BUILD
#include "SystemModuleHelpers.h"
#ifdef __EMSCRIPTEN__
#define GO_TOOL_CLASSES()
#else
// Editors and test tools
#define GO_TOOL_CLASSES() \
GO(BSPDebugger)\
GO(EntityEditor)\
GO(FormationEditor)\
GO(IATestSystems)\
GO(ScenarioEditor)
#endif

#define GO_ALL_CLASS() \
GO(AirUnitTypes)\
GO(AnimationSystems)\
GO(BonusTypes)\
GO(GameGraphics)\
GO(GameGUI)\
GO(GameManagers)\
GO(GroundUnitTypes)\
GO(GUISystems)\
GO(ParticleSystems)\
GO(PlayAreaElements)\
GO(SoundSystems)\
GO(WeaponTypes)\
GO_TOOL_CLASSES()

#define GO(CLASS) \
extern bool SystemModuleRegister_##CLASS(ISystem *piSystem);\
extern void SystemModuleUnregister_##CLASS(ISystem *piSystem);

extern "C" {
GO_ALL_CLASS()
}

#undef GO
#else
#ifndef WIN32
	#include <dlfcn.h>
	#include "valgrind.h"
#endif
#endif

CSystemModule::CSystemModule(void)
{
#ifndef STATIC_BUILD
#ifdef WIN32
	m_hModule=NULL;
#else
	m_pLibrary=NULL;
#endif
#endif
	
    m_piSystem=NULL;
    m_bRegistered=false;
}

CSystemModule::~CSystemModule(void)
{
}

bool CSystemModule::Init(std::string sPath,ISystem *piSystem)
{
    bool bOk=false;
	std::string sFileName=sPath;
    m_sPath=sPath;
#ifdef STATIC_BUILD
    printf("Init(\"%s\", piSystem=%p, this=%p)\n", sPath.c_str(), piSystem, this);
    #define GO(CLASS) \
    if(sPath == #CLASS) {\
        m_pSystemModuleRegister=(tSystemModuleRegister)SystemModuleRegister_##CLASS;\
        m_pSystemModuleUnregister=(tSystemModuleUnregister)SystemModuleUnregister_##CLASS;\
        bOk=true;\
    } else

    GO_ALL_CLASS() {};
    #undef GO
#else
#ifdef WIN32	
	char fileName[MAX_PATH]={0},fileExt[MAX_PATH]={0};
	_splitpath(sPath.c_str(),NULL,NULL,fileName,fileExt);
	sFileName=fileName;
	sFileName+=fileExt;
	sFileName+=".dll";
	
	m_hModule=LoadLibrary(sPath.c_str());
	bOk=(m_hModule!=NULL);
#else
	const char *pFileStart=strrchr(sPath.c_str(),'/');
	sFileName=pFileStart?pFileStart:sPath.c_str();
	sFileName+=".so";

	m_pLibrary=dlopen(sPath.c_str(),RTLD_LOCAL|RTLD_LAZY);
	bOk=(m_pLibrary!=NULL);
#endif
    if(!bOk)
    {
	  
      std::set<std::string> sPaths;
      std::set<std::string>::iterator iPaths;
      ISystemManager *piSystemManager=GetSystemManager();
      ISystemManagerPathControl *piPathControl=QI(ISystemManagerPathControl,piSystemManager);
      if(piPathControl)
      {
        piPathControl->GetLibraryPaths(&sPaths);

        for(iPaths=sPaths.begin();iPaths!=sPaths.end();iPaths++)
        {
          std::string sAlternatePath=*iPaths;
          sAlternatePath+=sFileName;
#ifdef WIN32
          m_hModule=LoadLibrary(sAlternatePath.c_str());
          if(m_hModule!=NULL){bOk=true;break;}
#else
		  m_pLibrary=dlopen(sAlternatePath.c_str(),RTLD_LOCAL|RTLD_LAZY);
		  if(m_pLibrary!=NULL){bOk=true;break;}
#endif
        }
      }
	  REL(piSystemManager);
	  REL(piPathControl);
    }
#ifdef WIN32    
	if(!bOk)
	{
	  RTTRACE("Failed to load library : %s : %d",sPath.c_str(),GetLastError());
	}

    if(m_hModule)
    {
        m_pSystemModuleRegister=(tSystemModuleRegister)GetProcAddress(m_hModule,"SystemModuleRegister");
        m_pSystemModuleUnregister=(tSystemModuleUnregister)GetProcAddress(m_hModule,"SystemModuleUnregister");
        if(m_pSystemModuleRegister!=NULL && m_pSystemModuleRegister!=NULL){bOk=true;}
		if(!bOk)
		{
		  RTTRACE("Failed to get library procedures: %s : %d",sPath.c_str(),GetLastError());
		}
    }
#else
	if(!bOk)
	{
	  RTTRACE("Failed to load library : %s : %s",sPath.c_str(),dlerror());
	}

    if(m_pLibrary)
    {
        m_pSystemModuleRegister=reinterpret_cast<tSystemModuleRegister>(reinterpret_cast<size_t>(dlsym(m_pLibrary,"SystemModuleRegister")));
        m_pSystemModuleUnregister=reinterpret_cast<tSystemModuleUnregister>(reinterpret_cast<size_t>(dlsym(m_pLibrary,"SystemModuleUnregister")));
        if(m_pSystemModuleRegister!=NULL && m_pSystemModuleRegister!=NULL){bOk=true;}
		if(!bOk)
		{
		  RTTRACE("Failed to get library procedures: %s : %s",sPath.c_str(),dlerror());
		}
    }
#endif
#endif //STATIC_BUILD

    if(bOk){bOk=m_bRegistered=piSystem->RegisterModule(this);}
    if(bOk){bOk=m_pSystemModuleRegister(piSystem);}
    if(bOk){m_piSystem=ADD(piSystem);}
    if(!bOk)
    {
        if(m_bRegistered){piSystem->UnregisterModule(this);m_bRegistered=false;}
#ifndef STATIC_BUILD
#ifdef WIN32
        if(m_hModule){FreeLibrary(m_hModule);m_hModule=NULL;}
#else
        if(m_pLibrary){dlclose(m_pLibrary);m_pLibrary=NULL;}
#endif
#endif // STATIC_BUILD
        m_pSystemModuleRegister=NULL;
        m_pSystemModuleUnregister=NULL;        
        m_sPath="";
    }
    return bOk;
}

void CSystemModule::Destroy()
{
    if(m_pSystemModuleUnregister){m_pSystemModuleUnregister(m_piSystem);}
    if(m_bRegistered){m_piSystem->UnregisterModule(this);m_bRegistered=false;}
#ifndef STATIC_BUILD
#ifdef WIN32
    if(m_hModule){FreeLibrary(m_hModule);m_hModule=NULL;}
#else
	if(!RUNNING_ON_VALGRIND)
	{
		// Do not release shared libraries if running on valgrind, otherwise symbols are not available when dumping memory leaks.
		if(m_pLibrary){dlclose(m_pLibrary);m_pLibrary=NULL;}
	}
#endif
#endif // STATIC_BUILD
    REL(m_piSystem);
}

std::string CSystemModule::GetName()
{
    return m_sPath;
}
