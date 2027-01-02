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

// The few functions that were used from the GLU library.
// Matrices are in OpenGL order: element [column*4+row].

#pragma once
#include <math.h>
#include <string.h>

inline void MultiplyGLMatrices(const double *pA,const double *pB,double *pResult)
{
	double pTemp[16];
	for(int c=0;c<4;c++)
	{
		for(int r=0;r<4;r++)
		{
			pTemp[c*4+r]=pA[r]*pB[c*4]+pA[4+r]*pB[c*4+1]+pA[8+r]*pB[c*4+2]+pA[12+r]*pB[c*4+3];
		}
	}
	memcpy(pResult,pTemp,sizeof(pTemp));
}

inline void GetPerspectiveGLMatrix(double dViewAngle,double dAspectRatio,double dNear,double dFar,double *pResult)
{
	double dCotangent=1.0/tan(dViewAngle*M_PI/360.0);
	memset(pResult,0,sizeof(double)*16);
	pResult[0]=dCotangent/dAspectRatio;
	pResult[5]=dCotangent;
	pResult[10]=-(dFar+dNear)/(dFar-dNear);
	pResult[11]=-1;
	pResult[14]=-2.0*dNear*dFar/(dFar-dNear);
}

// Restricts drawing to a small region around a point of the viewport.
inline void GetPickGLMatrix(double x,double y,double w,double h,const int *pnViewport,double *pResult)
{
	memset(pResult,0,sizeof(double)*16);
	pResult[0]=pnViewport[2]/w;
	pResult[5]=pnViewport[3]/h;
	pResult[10]=1;
	pResult[12]=(pnViewport[2]-2.0*(x-pnViewport[0]))/w;
	pResult[13]=(pnViewport[3]-2.0*(y-pnViewport[1]))/h;
	pResult[15]=1;
}

inline bool InvertGLMatrix(const double *pMatrix,double *pResult)
{
	double ppTemp[4][8];
	for(int r=0;r<4;r++)
	{
		for(int c=0;c<4;c++){ppTemp[r][c]=pMatrix[c*4+r];ppTemp[r][c+4]=(r==c)?1.0:0.0;}
	}
	for(int c=0;c<4;c++)
	{
		int nPivot=c;
		for(int r=c+1;r<4;r++){if(fabs(ppTemp[r][c])>fabs(ppTemp[nPivot][c])){nPivot=r;}}
		if(ppTemp[nPivot][c]==0){return false;}
		for(int x=0;x<8;x++){double d=ppTemp[c][x];ppTemp[c][x]=ppTemp[nPivot][x];ppTemp[nPivot][x]=d;}
		double dPivot=ppTemp[c][c];
		for(int x=0;x<8;x++){ppTemp[c][x]/=dPivot;}
		for(int r=0;r<4;r++)
		{
			if(r==c){continue;}
			double dFactor=ppTemp[r][c];
			for(int x=0;x<8;x++){ppTemp[r][x]-=ppTemp[c][x]*dFactor;}
		}
	}
	for(int r=0;r<4;r++)
	{
		for(int c=0;c<4;c++){pResult[c*4+r]=ppTemp[r][c+4];}
	}
	return true;
}

// From world to window coordinates.
inline bool ProjectGLPoint(const double *pPoint,const double *pModel,const double *pProjection,const int *pnViewport,double *pResult)
{
	double pMatrix[16],pTemp[4];
	MultiplyGLMatrices(pProjection,pModel,pMatrix);
	for(int r=0;r<4;r++){pTemp[r]=pMatrix[r]*pPoint[0]+pMatrix[4+r]*pPoint[1]+pMatrix[8+r]*pPoint[2]+pMatrix[12+r];}
	if(pTemp[3]==0){return false;}
	pResult[0]=pnViewport[0]+pnViewport[2]*(pTemp[0]/pTemp[3]*0.5+0.5);
	pResult[1]=pnViewport[1]+pnViewport[3]*(pTemp[1]/pTemp[3]*0.5+0.5);
	pResult[2]=pTemp[2]/pTemp[3]*0.5+0.5;
	return true;
}

// From window to world coordinates.
inline bool UnProjectGLPoint(const double *pPoint,const double *pModel,const double *pProjection,const int *pnViewport,double *pResult)
{
	double pMatrix[16],pTemp[4];
	MultiplyGLMatrices(pProjection,pModel,pMatrix);
	if(!InvertGLMatrix(pMatrix,pMatrix)){return false;}
	double x=(pPoint[0]-pnViewport[0])/pnViewport[2]*2.0-1.0;
	double y=(pPoint[1]-pnViewport[1])/pnViewport[3]*2.0-1.0;
	double z=pPoint[2]*2.0-1.0;
	for(int r=0;r<4;r++){pTemp[r]=pMatrix[r]*x+pMatrix[4+r]*y+pMatrix[8+r]*z+pMatrix[12+r];}
	if(pTemp[3]==0){return false;}
	for(int r=0;r<3;r++){pResult[r]=pTemp[r]/pTemp[3];}
	return true;
}
