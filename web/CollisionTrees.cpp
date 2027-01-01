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

// Makes the collision tree (.gbs) of a model (.gcm), which the game otherwise does when it loads the
// model for the first time. This does the same as COpenGLModel::LoadBSP(), but needs no graphics.
//
// usage: CollisionTrees <model.gcm> <tree.gbs>

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "GameRunTimeLib.h"
#include "VectorLib.h"
#include "GCMFiles.h"
#include "GBSFiles.h"

int main(int argc,char *argv[])
{
	CGCMFileType gcmFile;
	if(argc!=3 || !gcmFile.Open(argv[1]))
	{
		fprintf(stderr,"Failed to open the model\n");
		return 1;
	}

	std::vector<CPolygon*> vGeometry;
	for(unsigned long b=0;gcmFile.GetFrames() && b<gcmFile.GetFrameBuffers(0);b++)
	{
		unsigned long nVertexes=0,nFaces=0;
		float *pVertexArray=NULL;
		unsigned int *pFaceVertexIndexes=NULL;
		gcmFile.GetBufferVertexes(0,b,&nVertexes,&pVertexArray);
		gcmFile.GetBufferFaces(0,b,&nFaces,&pFaceVertexIndexes);
		for(unsigned long f=0;f<nFaces;f++)
		{
			CPolygon *pPolygon=new CPolygon;
			pPolygon->m_nVertexes=3;
			pPolygon->m_pVertexes=new CVector[3];
			for(int v=0;v<3;v++)
			{
				const float *pVertex=pVertexArray+(*pFaceVertexIndexes++)*3;
				pPolygon->m_pVertexes[v]=CVector(pVertex[0],pVertex[1],pVertex[2]);
			}
			pPolygon->CalcPlane();
			vGeometry.push_back(pPolygon);
		}
	}

	CBSPNode *pTree=BSPFromPolygonVector(NULL,1,&vGeometry,CONTENT_NODE,NULL,true);
	CGBSFileType gbsFile;
	if(!pTree || !gbsFile.Save(argv[2],pTree,NULL))
	{
		fprintf(stderr,"Failed to make %s\n",argv[2]);
		return 1;
	}
	return 0;
}
