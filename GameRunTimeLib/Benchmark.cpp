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

#include "./stdafx.h"
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <chrono>
#include "Benchmark.h"
#include "../GameGraphics/GameKeys.h"

static const int FRAME_TIME=16;
// The first frames of each phase load textures and shaders, they are not counted.
static const int WARMUP_FRAMES=60;
static const int SHOT_INTERVAL=150;

static bool             g_bActive=false;
static SBenchmarkConfig g_sConfig={0,-1,300,1200,1280,720,""};
static EBenchmarkPhase  g_ePhase=eBenchmarkPhase_None;
static int              g_nPhaseFrame=0;
static unsigned int     g_nTotalFrames=0;
static std::vector<double> g_vCPUTimes[eBenchmarkPhase_Count];
static std::vector<double> g_vTotalTimes[eBenchmarkPhase_Count];
static const char *g_pPhaseNames[eBenchmarkPhase_Count]={"none","demo","loading","level"};

bool BenchmarkInterpretCommandLine(const std::vector<std::string> &vParams)
{
	for(unsigned int x=0;x<vParams.size();x++)
	{
		const std::string &sParam=vParams[x];
		if(sParam=="--bench"){g_bActive=true;continue;}
		if(x+1>=vParams.size()){break;}
		const char *pValue=vParams[x+1].c_str();
		if(sParam=="--bench-level"){g_sConfig.nLevel=atoi(pValue)-1;}
		else if(sParam=="--bench-checkpoint"){g_sConfig.nCheckpoint=atoi(pValue);}
		else if(sParam=="--bench-demo-frames"){g_sConfig.nDemoFrames=atoi(pValue);}
		else if(sParam=="--bench-frames"){g_sConfig.nLevelFrames=atoi(pValue);}
		else if(sParam=="--bench-size"){sscanf(pValue,"%dx%d",&g_sConfig.nWidth,&g_sConfig.nHeight);}
		else if(sParam=="--bench-shots"){g_sConfig.sShotFolder=pValue;}
		else{continue;}
		x++;
	}
	return g_bActive;
}

bool BenchmarkIsActive(){return g_bActive;}
const SBenchmarkConfig &BenchmarkGetConfig(){return g_sConfig;}

void BenchmarkSetPhase(EBenchmarkPhase ePhase)
{
	g_ePhase=ePhase;
	g_nPhaseFrame=0;
	srand(1);
}

bool BenchmarkIsPhaseFinished()
{
	return g_nPhaseFrame>=(g_ePhase==eBenchmarkPhase_Demo?g_sConfig.nDemoFrames:g_sConfig.nLevelFrames);
}

double BenchmarkGetPreciseTime()
{
	return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

unsigned int BenchmarkGetVirtualTime()
{
	return 100000+g_nTotalFrames*FRAME_TIME;
}

bool BenchmarkIsKeyDown(unsigned int nKey)
{
	if(g_ePhase!=eBenchmarkPhase_Level){return false;}
	int nTime=g_nPhaseFrame*FRAME_TIME;
	switch(nKey)
	{
		// The second ones are the web version's.
		case GK_LCONTROL:
		case ' ':         return (nTime%200)<100;
		case GK_LMENU:
		case 'B':         return (nTime%6000)>5900;
		case GK_LEFT:     return (nTime%4000)<1000 || (nTime%4000)>=3000;
		case GK_RIGHT:    return (nTime%4000)>=1000 && (nTime%4000)<3000;
	}
	return false;
}

void BenchmarkAddFrame(double dCPUTime,double dTotalTime)
{
	g_nTotalFrames++;
	g_nPhaseFrame++;
	if(g_nPhaseFrame<=WARMUP_FRAMES || (g_ePhase!=eBenchmarkPhase_Demo && g_ePhase!=eBenchmarkPhase_Level)){return;}
	g_vCPUTimes[g_ePhase].push_back(dCPUTime);
	g_vTotalTimes[g_ePhase].push_back(dTotalTime);
}

std::string BenchmarkGetShotFileName()
{
	if(g_sConfig.sShotFolder=="" || (g_ePhase!=eBenchmarkPhase_Demo && g_ePhase!=eBenchmarkPhase_Level) || g_nPhaseFrame==0 || g_nPhaseFrame%SHOT_INTERVAL){return "";}
	char sName[100];
	snprintf(sName,sizeof(sName),"/%s%d-%04d.ppm",g_pPhaseNames[g_ePhase],g_ePhase==eBenchmarkPhase_Level?g_sConfig.nLevel+1:0,g_nPhaseFrame);
	return g_sConfig.sShotFolder+sName;
}

static double Percentile(const std::vector<double> &vTimes,double dFraction)
{
	return vTimes[(size_t)((vTimes.size()-1)*dFraction)];
}

static void PrintTimes(const char *pPhase,const char *pName,std::vector<double> &vTimes)
{
	if(vTimes.empty()){return;}
	std::sort(vTimes.begin(),vTimes.end());
	double dSum=0;
	for(unsigned int x=0;x<vTimes.size();x++){dSum+=vTimes[x];}
	printf("BENCH %-5s %-5s frames=%d average=%.3f median=%.3f p95=%.3f max=%.3f ms\n",pPhase,pName,(int)vTimes.size(),
		dSum/vTimes.size(),Percentile(vTimes,0.5),Percentile(vTimes,0.95),vTimes.back());
}

void BenchmarkPrintResults()
{
	for(int x=eBenchmarkPhase_Demo;x<eBenchmarkPhase_Count;x++)
	{
		PrintTimes(g_pPhaseNames[x],"cpu",g_vCPUTimes[x]);
		PrintTimes(g_pPhaseNames[x],"total",g_vTotalTimes[x]);
	}
	fflush(stdout);
}
