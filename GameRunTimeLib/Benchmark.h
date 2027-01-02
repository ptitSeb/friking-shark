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

// Benchmark: GameEngine --bench [--bench-level N] [--bench-checkpoint N]
//            [--bench-demo-frames N] [--bench-frames N] [--bench-size WxH] [--bench-shots folder]
//
// Runs the demo and one level with a fixed time step, a fixed random seed and scripted keys,
// prints the frame times, and never writes the player files. Only for static builds: otherwise
// each module has its own copy of this state.

#pragma once
#include <string>
#include <vector>

enum EBenchmarkPhase
{
	eBenchmarkPhase_None,
	eBenchmarkPhase_Demo,
	eBenchmarkPhase_Loading,
	eBenchmarkPhase_Level,
	eBenchmarkPhase_Count
};

struct SBenchmarkConfig
{
	int nLevel;
	int nCheckpoint;
	int nDemoFrames;
	int nLevelFrames;
	int nWidth;
	int nHeight;
	std::string sShotFolder;
};

// Returns true if the parameters ask for a benchmark.
bool BenchmarkInterpretCommandLine(const std::vector<std::string> &vParams);
bool BenchmarkIsActive();
const SBenchmarkConfig &BenchmarkGetConfig();

// Starting a phase also resets the random seed.
void BenchmarkSetPhase(EBenchmarkPhase ePhase);
bool BenchmarkIsPhaseFinished();

// Milliseconds, with fractions. Always the real time.
double BenchmarkGetPreciseTime();
// Milliseconds, moves 16 ms per frame.
unsigned int BenchmarkGetVirtualTime();
bool BenchmarkIsKeyDown(unsigned int nKey);

// Called by the viewport after each frame.
void BenchmarkAddFrame(double dCPUTime,double dTotalTime);
// Empty if this frame should not be saved.
std::string BenchmarkGetShotFileName();
void BenchmarkPrintResults();
