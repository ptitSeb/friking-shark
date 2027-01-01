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

// See GLESShim.h

#define GLES_SHIM_IMPLEMENTATION
#include "GLESShim.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace gles
{
namespace
{

const int TEXTURE_UNITS=4;
const int MAX_LIGHTS=8;
const int LIGHT_VECTORS=6;
const int MAX_ATTRIBUTES=3+TEXTURE_UNITS; // vertex, normal, color, texture coordinates
const int STREAM_BUFFERS=64;
const int MAX_QUADS=16384;                // as many as 16 bit indices can reach

// The uniforms and attributes have the names of the built-in variables, with fs_ instead of gl_.
// fs_Lights has for each light: ambient, diffuse, specular, position, half vector, attenuation.
const char *COMMON_PRELUDE=
"#version 300 es\n"
"precision highp float;\n"
"precision highp int;\n"
"#define texture2D texture\n"
"#define main fs_GameMain\n"
"uniform mat4 fs_ModelViewMatrix;\n"
"uniform mat3 fs_NormalMatrix;\n"
"uniform mat4 fs_TextureMatrix[4];\n"
"uniform vec4 fs_Lights[48];\n"
"uniform vec4 fs_LightModelAmbient;\n"
"uniform vec4 fs_MaterialSpecular;\n"
"uniform float fs_MaterialShininess;\n"
"uniform vec4 fs_FogColor;\n"
"uniform float fs_PointSize;\n";

const char *VERTEX_PRELUDE=
"#define varying out\n"
"layout(location=0) in vec4 fs_Vertex;\n"
"layout(location=1) in vec3 fs_Normal;\n"
"layout(location=2) in vec4 fs_VertexColor;\n"
"layout(location=3) in vec4 fs_MultiTexCoord0;\n"
"layout(location=4) in vec4 fs_MultiTexCoord1;\n"
"layout(location=5) in vec4 fs_MultiTexCoord2;\n"
"layout(location=6) in vec4 fs_MultiTexCoord3;\n"
"uniform mat4 fs_ModelViewProjectionMatrix;\n"
"vec4 ftransform(){return fs_ModelViewProjectionMatrix*fs_Vertex;}\n"
"varying vec4 fs_Color;\n";

const char *VERTEX_EPILOGUE=
"\n#undef main\n"
"void main()\n"
"{\n"
"	fs_Color=vec4(0.0);\n"
"	fs_GameMain();\n"
"	fs_Color=clamp(fs_Color,0.0,1.0);\n"
"	gl_PointSize=fs_PointSize+1.0;\n"
"}\n";

const char *FRAGMENT_PRELUDE=
"#define varying in\n"
"varying vec4 fs_Color;\n"
"out vec4 fs_FragColor;\n";

// Points are round and smooth. They never have textures.
const char *FRAGMENT_EPILOGUE=
"\n#undef main\n"
"void main()\n"
"{\n"
"	fs_GameMain();\n"
"#ifndef ENABLE_TEXTURES\n"
"	if(fs_PointSize>0.0)\n"
"	{\n"
"		float fDistance=distance(gl_PointCoord,vec2(0.5))*(fs_PointSize+1.0);\n"
"		fs_FragColor.a*=clamp(fs_PointSize*0.5-fDistance+0.5,0.0,1.0);\n"
"	}\n"
"#endif\n"
"}\n";

// For everything that is drawn without a shader, without texture the unit has a white one.
const char *FIXED_VERTEX_SHADER=
"void main()\n"
"{\n"
"	gl_Position=ftransform();\n"
"	gl_FrontColor=gl_Color;\n"
"	gl_TexCoord[0]=gl_MultiTexCoord0;\n"
"}\n";

const char *FIXED_FRAGMENT_SHADER=
"uniform sampler2D Texture0;\n"
"void main()\n"
"{\n"
"	gl_FragColor=gl_Color*texture2D(Texture0,gl_TexCoord[0].xy);\n"
"}\n";

struct SMatrix
{
	float m[16];
	// Two matrices with the same version are the same.
	unsigned int nVersion;

	SMatrix(){memset(m,0,sizeof(m));m[0]=m[5]=m[10]=m[15]=1;nVersion=1;}
};

struct SVertex
{
	float   x,y,z;
	float   s,t;
	uint8_t pColor[4];
};

// What glPushAttrib() saves.
struct SState
{
	bool   bCullFace;
	bool   bDepthTest;
	bool   bBlend;
	bool   bScissor;
	bool   bDepthMask;
	bool   bOutlines;
	GLenum eBlendSource;
	GLenum eBlendTarget;
	GLenum eDepthFunction;
	int    pScissor[4];
	int    pViewport[4];
	bool   pbTextures[TEXTURE_UNITS];
	GLuint pnTextures[TEXTURE_UNITS];
	int    nActiveUnit;
	GLenum eMatrixMode;
	float  pColor[4];
	float  fPointSize;

	SState()
	{
		memset(this,0,sizeof(*this));
		bDepthMask=true;
		eBlendSource=GL_ONE;
		eBlendTarget=GL_ZERO;
		eDepthFunction=GL_LESS;
		eMatrixMode=GL_MODELVIEW;
		pColor[0]=pColor[1]=pColor[2]=pColor[3]=1;
		fPointSize=1;
	}
};

struct SProgram
{
	GLint nModelView;
	GLint nModelViewProjection;
	GLint nNormal;
	GLint pnTextures[TEXTURE_UNITS];
	GLint nLights;
	GLint nLightModel;
	GLint nSpecular;
	GLint nShininess;
	GLint nFogColor;
	GLint nPointSize;

	// What the program has now
	unsigned int nModelViewVersion;
	unsigned int nProjectionVersion;
	unsigned int pnTextureVersions[TEXTURE_UNITS];
	unsigned int nLightsVersion;
	float        pLights[MAX_LIGHTS*LIGHT_VECTORS*4];
	float        pLightModel[4];
	float        pSpecular[4];
	float        fShininess;
	float        pFogColor[4];
	float        fPointSize;
};

struct SArray
{
	bool        bEnabled;
	GLint       nSize;
	GLsizei     nStride;
	GLuint      nBuffer;
	const char *pPointer;
};

struct SVertexArray
{
	GLuint      nVertexArray;
	GLuint      nIndexBuffer;
	unsigned    nEnabled;
	const char *ppPointers[MAX_ATTRIBUTES];
};

enum EPrimitive
{
	ePrimitive_Quads,
	ePrimitive_Triangles,
	ePrimitive_Lines,
	ePrimitive_Points
};

// glBegin() blocks that wait for more with the same state. The vertices are in eye space.
struct SBatch
{
	std::vector<SVertex> vVertices;
	EPrimitive           ePrimitive;
	SState               sState;
	SMatrix              mProjection;
};

struct SContext
{
	bool   bInitialized;
	SState sState;                  // what the game wants
	SState sApplied;                // what WebGL has
	int    nAppliedUnit;
	std::vector<SState> vStates;

	std::vector<SMatrix> vModelView;
	std::vector<SMatrix> vProjection;
	std::vector<SMatrix> pvTexture[TEXTURE_UNITS];
	unsigned int nLastVersion;

	float        pLights[MAX_LIGHTS*LIGHT_VECTORS*4];
	unsigned int nLightsVersion;
	float        pLightModel[4];
	float        pSpecular[4];
	float        fShininess;
	float        pFogColor[4];

	GLuint nProgram;                // what the game wants, 0 for none
	GLuint nAppliedProgram;
	GLuint nFixedProgram;
	GLuint nWhiteTexture;
	std::unordered_map<GLuint,SProgram> mPrograms;
	std::unordered_map<GLuint,GLenum>   mShaderTypes;

	SArray pArrays[MAX_ATTRIBUTES];
	int    nClientUnit;
	GLuint nArrayBuffer;
	GLuint nIndexBuffer;
	GLuint nAppliedVertexArray;
	std::unordered_map<GLuint,std::vector<SVertexArray> > mVertexArrays;

	GLuint pnStreamBuffers[STREAM_BUFFERS];
	GLuint pnStreamArrays[STREAM_BUFFERS];
	GLuint nQuadIndices;
	int    nStream;
	std::vector<SVertex> vStream;   // only a buffer

	SBatch sBatch;
	GLenum eBeginMode;
	SVertex sVertex;
	std::vector<SVertex> vBlock;    // between glBegin() and glEnd()

	unsigned int nDrawCalls;

	SContext()
	{
		bInitialized=false;
		nAppliedUnit=0;
		vModelView.resize(1);
		vProjection.resize(1);
		for(int x=0;x<TEXTURE_UNITS;x++){pvTexture[x].resize(1);}
		nLastVersion=1;
		memset(pLights,0,sizeof(pLights));
		nLightsVersion=1;
		pLightModel[0]=pLightModel[1]=pLightModel[2]=0.2f;pLightModel[3]=1;
		pSpecular[0]=pSpecular[1]=pSpecular[2]=0;pSpecular[3]=1;
		fShininess=0;
		memset(pFogColor,0,sizeof(pFogColor));
		nProgram=nAppliedProgram=nFixedProgram=nWhiteTexture=0;
		memset(pArrays,0,sizeof(pArrays));
		nClientUnit=0;
		nArrayBuffer=nIndexBuffer=nAppliedVertexArray=nQuadIndices=0;
		nStream=0;
		eBeginMode=0;
		memset(&sVertex,0,sizeof(sVertex));
		nDrawCalls=0;
	}
};

SContext g;

void MultiplyMatrices(const float *pA,const float *pB,float *pResult)
{
	float pTemp[16];
	for(int c=0;c<4;c++)
	{
		for(int r=0;r<4;r++)
		{
			pTemp[c*4+r]=pA[r]*pB[c*4]+pA[4+r]*pB[c*4+1]+pA[8+r]*pB[c*4+2]+pA[12+r]*pB[c*4+3];
		}
	}
	memcpy(pResult,pTemp,sizeof(pTemp));
}

std::vector<SMatrix> &CurrentStack()
{
	if(g.sState.eMatrixMode==GL_PROJECTION){return g.vProjection;}
	if(g.sState.eMatrixMode==GL_TEXTURE){return g.pvTexture[g.sState.nActiveUnit];}
	return g.vModelView;
}

// Changes the matrix on top of the current stack.
SMatrix &ChangeMatrix()
{
	SMatrix &matrix=CurrentStack().back();
	matrix.nVersion=++g.nLastVersion;
	return matrix;
}

////////////////////////////////////////////////////////////////////////////////
// Shaders

bool IsIdentifier(char c){return (c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_';}

// "[x]" or ".name" at nPos, without the brackets or the dot.
std::string TakeSuffix(const std::string &sSource,size_t &nPos,char cStart)
{
	std::string sResult;
	if(nPos>=sSource.length() || sSource[nPos]!=cStart){return sResult;}
	nPos++;
	if(cStart=='[')
	{
		while(nPos<sSource.length() && sSource[nPos]!=']'){sResult+=sSource[nPos++];}
		nPos++;
	}
	else
	{
		while(nPos<sSource.length() && IsIdentifier(sSource[nPos])){sResult+=sSource[nPos++];}
	}
	return sResult;
}

// GLSL 1.20 to GLSL ES 3.00. Names with gl_ cannot be defined as macros there.
std::string ConvertShader(GLenum eType,const std::string &sSource)
{
	bool bVertex=(eType==GL_VERTEX_SHADER);
	std::set<std::string> sTexCoords;
	std::string sResult;
	size_t nPos=0;
	while(nPos<sSource.length())
	{
		if(!IsIdentifier(sSource[nPos])){sResult+=sSource[nPos++];continue;}
		size_t nEnd=nPos;
		while(nEnd<sSource.length() && IsIdentifier(sSource[nEnd])){nEnd++;}
		std::string sName=sSource.substr(nPos,nEnd-nPos);
		nPos=nEnd;

		if(sName.compare(0,3,"gl_")!=0 || sName=="gl_Position"){sResult+=sName;continue;}

		if(sName=="gl_LightSource")
		{
			static const char *ppFields[LIGHT_VECTORS]={"ambient","diffuse","specular","position","halfVector",""};
			std::string sIndex=TakeSuffix(sSource,nPos,'[');
			std::string sField=TakeSuffix(sSource,nPos,'.');
			std::string sSuffix;
			int nField=LIGHT_VECTORS-1;
			if(sField=="constantAttenuation"){sSuffix=".x";}
			else if(sField=="linearAttenuation"){sSuffix=".y";}
			else if(sField=="quadraticAttenuation"){sSuffix=".z";}
			else{nField=0;while(nField<LIGHT_VECTORS-1 && sField!=ppFields[nField]){nField++;}}
			sResult+="fs_Lights[("+sIndex+")*6+"+std::to_string(nField)+"]"+sSuffix;
		}
		else if(sName=="gl_TexCoord")
		{
			// Single variables, so that unused ones cost nothing. The index can be a macro.
			std::string sIndex=TakeSuffix(sSource,nPos,'[');
			size_t nDefine=sSource.find("#define "+sIndex+" ");
			if(nDefine!=std::string::npos){sIndex=sSource.substr(nDefine+9+sIndex.length(),1);}
			if(sIndex.length()==1 && sIndex[0]>='0' && sIndex[0]<='9'){sTexCoords.insert(sIndex);}
			sResult+="fs_TexCoord"+sIndex;
		}
		else if(sName=="gl_FrontMaterial")
		{
			sResult+=(TakeSuffix(sSource,nPos,'.')=="shininess")?"fs_MaterialShininess":"fs_MaterialSpecular";
		}
		else if(sName=="gl_LightModel"){TakeSuffix(sSource,nPos,'.');sResult+="fs_LightModelAmbient";}
		else if(sName=="gl_Fog"){TakeSuffix(sSource,nPos,'.');sResult+="fs_FogColor";}
		else if(sName=="gl_FrontColor"){sResult+="fs_Color";}
		else if(sName=="gl_Color"){sResult+=bVertex?"fs_VertexColor":"fs_Color";}
		else{sResult+="fs_"+sName.substr(3);}
	}

	std::string sPrelude=COMMON_PRELUDE;
	sPrelude+=bVertex?VERTEX_PRELUDE:FRAGMENT_PRELUDE;
	for(std::set<std::string>::iterator i=sTexCoords.begin();i!=sTexCoords.end();i++)
	{
		sPrelude+="varying vec4 fs_TexCoord"+*i+";\n";
	}
	return sPrelude+"#line 1\n"+sResult+(bVertex?VERTEX_EPILOGUE:FRAGMENT_EPILOGUE);
}

void FindLocations(GLuint nProgram)
{
	SProgram program;
	memset(&program,0,sizeof(program));
	program.nModelView=glGetUniformLocation(nProgram,"fs_ModelViewMatrix");
	program.nModelViewProjection=glGetUniformLocation(nProgram,"fs_ModelViewProjectionMatrix");
	program.nNormal=glGetUniformLocation(nProgram,"fs_NormalMatrix");
	for(int x=0;x<TEXTURE_UNITS;x++)
	{
		program.pnTextures[x]=glGetUniformLocation(nProgram,("fs_TextureMatrix["+std::to_string(x)+"]").c_str());
	}
	program.nLights=glGetUniformLocation(nProgram,"fs_Lights");
	program.nLightModel=glGetUniformLocation(nProgram,"fs_LightModelAmbient");
	program.nSpecular=glGetUniformLocation(nProgram,"fs_MaterialSpecular");
	program.nShininess=glGetUniformLocation(nProgram,"fs_MaterialShininess");
	program.nFogColor=glGetUniformLocation(nProgram,"fs_FogColor");
	program.nPointSize=glGetUniformLocation(nProgram,"fs_PointSize");
	g.mPrograms[nProgram]=program;
}

void ApplyProgram(GLuint nProgram)
{
	if(g.nAppliedProgram==nProgram){return;}
	g.nAppliedProgram=nProgram;
	glUseProgram(nProgram);
}

GLuint CompileFixedShader(GLenum eType,const char *pSource)
{
	GLuint nShader=glCreateShader(eType);
	std::string sSource=ConvertShader(eType,pSource);
	const char *pConverted=sSource.c_str();
	glShaderSource(nShader,1,&pConverted,NULL);
	glCompileShader(nShader);
	return nShader;
}

////////////////////////////////////////////////////////////////////////////////
// Sending the state

void ApplyVertexArray(GLuint nVertexArray)
{
	if(g.nAppliedVertexArray==nVertexArray){return;}
	g.nAppliedVertexArray=nVertexArray;
	glBindVertexArray(nVertexArray);
}

void Initialize()
{
	if(g.bInitialized){return;}
	g.bInitialized=true;

	glGetIntegerv(GL_VIEWPORT,g.sState.pViewport);
	memcpy(g.sApplied.pViewport,g.sState.pViewport,sizeof(g.sState.pViewport));
	memcpy(g.sState.pScissor,g.sState.pViewport,sizeof(g.sState.pViewport));
	memcpy(g.sApplied.pScissor,g.sState.pViewport,sizeof(g.sState.pViewport));

	GLuint nVertexShader=CompileFixedShader(GL_VERTEX_SHADER,FIXED_VERTEX_SHADER);
	GLuint nFragmentShader=CompileFixedShader(GL_FRAGMENT_SHADER,FIXED_FRAGMENT_SHADER);
	g.nFixedProgram=glCreateProgram();
	glAttachShader(g.nFixedProgram,nVertexShader);
	glAttachShader(g.nFixedProgram,nFragmentShader);
	glLinkProgram(g.nFixedProgram);
	GLint nLinked=0;
	glGetProgramiv(g.nFixedProgram,GL_LINK_STATUS,&nLinked);
	if(!nLinked)
	{
		char sLog[1024]={0};
		glGetShaderInfoLog(nVertexShader,sizeof(sLog),NULL,sLog);
		fprintf(stderr,"GLESShim: %s\n",sLog);
		glGetShaderInfoLog(nFragmentShader,sizeof(sLog),NULL,sLog);
		fprintf(stderr,"GLESShim: %s\n",sLog);
	}
	glDeleteShader(nVertexShader);
	glDeleteShader(nFragmentShader);
	FindLocations(g.nFixedProgram);

	const uint8_t pWhite[4]={255,255,255,255};
	glGenTextures(1,&g.nWhiteTexture);
	glBindTexture(GL_TEXTURE_2D,g.nWhiteTexture);
	glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,pWhite);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
	g.sApplied.pnTextures[0]=g.nWhiteTexture;

	std::vector<uint16_t> vIndices(MAX_QUADS*6);
	for(int x=0;x<MAX_QUADS;x++)
	{
		uint16_t *pIndices=&vIndices[x*6];
		pIndices[0]=x*4;  pIndices[1]=x*4+1;pIndices[2]=x*4+2;
		pIndices[3]=x*4;  pIndices[4]=x*4+2;pIndices[5]=x*4+3;
	}
	glGenBuffers(1,&g.nQuadIndices);
	glGenBuffers(STREAM_BUFFERS,g.pnStreamBuffers);
	glGenVertexArrays(STREAM_BUFFERS,g.pnStreamArrays);
	for(int x=0;x<STREAM_BUFFERS;x++)
	{
		ApplyVertexArray(g.pnStreamArrays[x]);
		glBindBuffer(GL_ARRAY_BUFFER,g.pnStreamBuffers[x]);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,g.nQuadIndices);
		if(x==0){glBufferData(GL_ELEMENT_ARRAY_BUFFER,vIndices.size()*sizeof(uint16_t),&vIndices[0],GL_STATIC_DRAW);}
		glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(SVertex),(void*)0);
		glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(SVertex),(void*)12);
		glVertexAttribPointer(2,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(SVertex),(void*)20);
		glEnableVertexAttribArray(0);
		glEnableVertexAttribArray(2);
		glEnableVertexAttribArray(3);
	}
	glVertexAttrib3f(1,0,0,1);
}

void ApplyCap(GLenum eCap,bool bNew,bool &bApplied)
{
	if(bNew==bApplied){return;}
	bApplied=bNew;
	if(bNew){glEnable(eCap);}else{glDisable(eCap);}
}

void ApplyTexture(int nUnit,GLuint nTexture)
{
	if(g.sApplied.pnTextures[nUnit]==nTexture){return;}
	if(g.nAppliedUnit!=nUnit){g.nAppliedUnit=nUnit;glActiveTexture(GL_TEXTURE0+nUnit);}
	g.sApplied.pnTextures[nUnit]=nTexture;
	glBindTexture(GL_TEXTURE_2D,nTexture);
}

void ApplyState(const SState &s,bool bShader)
{
	SState &a=g.sApplied;
	ApplyCap(GL_CULL_FACE,s.bCullFace,a.bCullFace);
	ApplyCap(GL_DEPTH_TEST,s.bDepthTest,a.bDepthTest);
	ApplyCap(GL_BLEND,s.bBlend,a.bBlend);
	ApplyCap(GL_SCISSOR_TEST,s.bScissor,a.bScissor);
	if(s.bDepthMask!=a.bDepthMask){a.bDepthMask=s.bDepthMask;glDepthMask(s.bDepthMask);}
	if(s.bBlend && (s.eBlendSource!=a.eBlendSource || s.eBlendTarget!=a.eBlendTarget))
	{
		a.eBlendSource=s.eBlendSource;
		a.eBlendTarget=s.eBlendTarget;
		glBlendFunc(s.eBlendSource,s.eBlendTarget);
	}
	if(s.bDepthTest && s.eDepthFunction!=a.eDepthFunction){a.eDepthFunction=s.eDepthFunction;glDepthFunc(s.eDepthFunction);}
	if(s.bScissor && memcmp(s.pScissor,a.pScissor,sizeof(s.pScissor))!=0)
	{
		memcpy(a.pScissor,s.pScissor,sizeof(s.pScissor));
		glScissor(s.pScissor[0],s.pScissor[1],s.pScissor[2],s.pScissor[3]);
	}
	if(memcmp(s.pViewport,a.pViewport,sizeof(s.pViewport))!=0)
	{
		memcpy(a.pViewport,s.pViewport,sizeof(s.pViewport));
		glViewport(s.pViewport[0],s.pViewport[1],s.pViewport[2],s.pViewport[3]);
	}
	if(bShader)
	{
		// Shaders don't use units without texture.
		for(int x=0;x<TEXTURE_UNITS;x++){if(s.pnTextures[x]){ApplyTexture(x,s.pnTextures[x]);}}
	}
	else
	{
		ApplyTexture(0,(s.pbTextures[0] && s.pnTextures[0])?s.pnTextures[0]:g.nWhiteTexture);
	}
}

// Sends a value that has changed.
bool UpdateValue(float *pApplied,const float *pNew,int nCount)
{
	if(memcmp(pApplied,pNew,nCount*sizeof(float))==0){return false;}
	memcpy(pApplied,pNew,nCount*sizeof(float));
	return true;
}

void SendNormalMatrix(GLint nLocation,const float *m)
{
	// Transposed inverse of the upper left 3x3
	float n[9];
	n[0]=m[5]*m[10]-m[9]*m[6];n[1]=m[8]*m[6]-m[4]*m[10];n[2]=m[4]*m[9]-m[8]*m[5];
	n[3]=m[9]*m[2]-m[1]*m[10];n[4]=m[0]*m[10]-m[8]*m[2];n[5]=m[8]*m[1]-m[0]*m[9];
	n[6]=m[1]*m[6]-m[5]*m[2];n[7]=m[4]*m[2]-m[0]*m[6];n[8]=m[0]*m[5]-m[4]*m[1];
	float fDeterminant=m[0]*n[0]+m[4]*n[3]+m[8]*n[6];
	if(fDeterminant!=0){for(int x=0;x<9;x++){n[x]/=fDeterminant;}}
	glUniformMatrix3fv(nLocation,1,GL_FALSE,n);
}

void SendUniforms(const SMatrix &modelView,const SMatrix &projection,bool bPoints)
{
	SProgram &program=g.mPrograms[g.nAppliedProgram];
	bool bNewModelView=(program.nModelViewVersion!=modelView.nVersion);
	if(bNewModelView || program.nProjectionVersion!=projection.nVersion)
	{
		program.nModelViewVersion=modelView.nVersion;
		program.nProjectionVersion=projection.nVersion;
		float pMatrix[16];
		MultiplyMatrices(projection.m,modelView.m,pMatrix);
		glUniformMatrix4fv(program.nModelViewProjection,1,GL_FALSE,pMatrix);
		if(bNewModelView && program.nModelView!=-1){glUniformMatrix4fv(program.nModelView,1,GL_FALSE,modelView.m);}
		if(bNewModelView && program.nNormal!=-1){SendNormalMatrix(program.nNormal,modelView.m);}
	}
	for(int x=0;x<TEXTURE_UNITS;x++)
	{
		const SMatrix &matrix=g.pvTexture[x].back();
		if(program.pnTextures[x]!=-1 && program.pnTextureVersions[x]!=matrix.nVersion)
		{
			program.pnTextureVersions[x]=matrix.nVersion;
			glUniformMatrix4fv(program.pnTextures[x],1,GL_FALSE,matrix.m);
		}
	}
	if(program.nLights!=-1 && program.nLightsVersion!=g.nLightsVersion)
	{
		program.nLightsVersion=g.nLightsVersion;
		if(UpdateValue(program.pLights,g.pLights,MAX_LIGHTS*LIGHT_VECTORS*4)){glUniform4fv(program.nLights,MAX_LIGHTS*LIGHT_VECTORS,g.pLights);}
	}
	if(program.nLightModel!=-1 && UpdateValue(program.pLightModel,g.pLightModel,4)){glUniform4fv(program.nLightModel,1,g.pLightModel);}
	if(program.nSpecular!=-1 && UpdateValue(program.pSpecular,g.pSpecular,4)){glUniform4fv(program.nSpecular,1,g.pSpecular);}
	if(program.nShininess!=-1 && UpdateValue(&program.fShininess,&g.fShininess,1)){glUniform1f(program.nShininess,g.fShininess);}
	if(program.nFogColor!=-1 && UpdateValue(program.pFogColor,g.pFogColor,4)){glUniform4fv(program.nFogColor,1,g.pFogColor);}
	float fPointSize=bPoints?g.sState.fPointSize:0;
	if(program.nPointSize!=-1 && UpdateValue(&program.fPointSize,&fPointSize,1)){glUniform1f(program.nPointSize,fPointSize);}
}

void DrawStream(EPrimitive ePrimitive,const std::vector<SVertex> &vVertices)
{
	g.nStream=(g.nStream+1)%STREAM_BUFFERS;
	ApplyVertexArray(g.pnStreamArrays[g.nStream]);
	glBindBuffer(GL_ARRAY_BUFFER,g.pnStreamBuffers[g.nStream]);
	glBufferData(GL_ARRAY_BUFFER,vVertices.size()*sizeof(SVertex),&vVertices[0],GL_STREAM_DRAW);
	g.nDrawCalls++;
	switch(ePrimitive)
	{
		case ePrimitive_Quads:glDrawElements(GL_TRIANGLES,vVertices.size()/4*6,GL_UNSIGNED_SHORT,NULL);break;
		case ePrimitive_Triangles:glDrawArrays(GL_TRIANGLES,0,vVertices.size());break;
		case ePrimitive_Lines:glDrawArrays(GL_LINES,0,vVertices.size());break;
		case ePrimitive_Points:glDrawArrays(GL_POINTS,0,vVertices.size());break;
	}
}

// Draws what waits. Has to be called before anything else is drawn or changed for real.
void FlushBatch()
{
	Initialize();
	if(g.sBatch.vVertices.empty()){return;}
	static const SMatrix identity;
	ApplyState(g.sBatch.sState,false);
	ApplyProgram(g.nFixedProgram);
	SendUniforms(identity,g.sBatch.mProjection,false);
	DrawStream(g.sBatch.ePrimitive,g.sBatch.vVertices);
	g.sBatch.vVertices.clear();
}

// True if the blocks of both states can be drawn together.
bool IsSameForBatch(const SState &a,const SState &b)
{
	GLuint nTextureA=a.pbTextures[0]?a.pnTextures[0]:0;
	GLuint nTextureB=b.pbTextures[0]?b.pnTextures[0]:0;
	return nTextureA==nTextureB && a.bCullFace==b.bCullFace && a.bDepthTest==b.bDepthTest &&
		a.bDepthMask==b.bDepthMask && (!a.bDepthTest || a.eDepthFunction==b.eDepthFunction) &&
		a.bBlend==b.bBlend && (!a.bBlend || (a.eBlendSource==b.eBlendSource && a.eBlendTarget==b.eBlendTarget)) &&
		a.bScissor==b.bScissor && (!a.bScissor || memcmp(a.pScissor,b.pScissor,sizeof(a.pScissor))==0) &&
		memcmp(a.pViewport,b.pViewport,sizeof(a.pViewport))==0;
}

void PrepareDraw(bool bPoints)
{
	FlushBatch();
	ApplyState(g.sState,g.nProgram!=0);
	ApplyProgram(g.nProgram?g.nProgram:g.nFixedProgram);
	SendUniforms(g.vModelView.back(),g.vProjection.back(),bPoints);
}

// The texture that the next call changes.
void PrepareTextureChange()
{
	FlushBatch();
	int nUnit=g.sState.nActiveUnit;
	if(g.nAppliedUnit!=nUnit){g.nAppliedUnit=nUnit;glActiveTexture(GL_TEXTURE0+nUnit);}
	ApplyTexture(nUnit,g.sState.pnTextures[nUnit]);
}

void SetCap(GLenum eCap,bool bEnabled)
{
	switch(eCap)
	{
		case GL_CULL_FACE:g.sState.bCullFace=bEnabled;break;
		case GL_DEPTH_TEST:g.sState.bDepthTest=bEnabled;break;
		case GL_BLEND:g.sState.bBlend=bEnabled;break;
		case GL_SCISSOR_TEST:g.sState.bScissor=bEnabled;break;
		case GL_TEXTURE_2D:g.sState.pbTextures[g.sState.nActiveUnit]=bEnabled;break;
		default:break; // the shaders do the rest
	}
}

uint8_t ColorToByte(float fValue)
{
	return (uint8_t)((fValue<0?0:(fValue>1?1:fValue))*255.0f+0.5f);
}

void SetPointer(int nAttribute,GLint nSize,GLsizei nStride,const void *pPointer)
{
	SArray &array=g.pArrays[nAttribute];
	array.nSize=nSize;
	array.nStride=nStride?nStride:nSize*sizeof(float);
	array.nBuffer=g.nArrayBuffer;
	array.pPointer=(const char*)pPointer;
}

int GetAttribute(GLenum eArray)
{
	if(eArray==GL_VERTEX_ARRAY){return 0;}
	if(eArray==GL_NORMAL_ARRAY){return 1;}
	if(eArray==GL_COLOR_ARRAY){return 2;}
	return 3+g.nClientUnit;
}

} // namespace

////////////////////////////////////////////////////////////////////////////////
// State

void Enable(GLenum eCap){SetCap(eCap,true);}
void Disable(GLenum eCap){SetCap(eCap,false);}
void PushAttrib(GLbitfield){g.vStates.push_back(g.sState);}
void PopAttrib()
{
	if(g.vStates.empty()){return;}
	g.sState=g.vStates.back();
	g.vStates.pop_back();
}

void GetBooleanv(GLenum eName,GLboolean *pbValues)
{
	if(eName==GL_SCISSOR_TEST){*pbValues=g.sState.bScissor;}
	else{glGetBooleanv(eName,pbValues);}
}

void GetIntegerv(GLenum eName,GLint *pnValues)
{
	if(eName==GL_MAX_LIGHTS){*pnValues=MAX_LIGHTS;}
	else if(eName==GL_MAX_TEXTURE_UNITS){*pnValues=TEXTURE_UNITS;}
	else if(eName==GL_VIEWPORT){memcpy(pnValues,g.sState.pViewport,sizeof(g.sState.pViewport));}
	else if(eName==GL_TEXTURE_BINDING_2D){*pnValues=g.sState.pnTextures[g.sState.nActiveUnit];}
	else{glGetIntegerv(eName,pnValues);}
}

void GetDoublev(GLenum eName,GLdouble *pdValues)
{
	if(eName==GL_SCISSOR_BOX)
	{
		Initialize();
		for(int x=0;x<4;x++){pdValues[x]=g.sState.pScissor[x];}
		return;
	}
	const SMatrix &matrix=(eName==GL_PROJECTION_MATRIX)?g.vProjection.back():g.vModelView.back();
	for(int x=0;x<16;x++){pdValues[x]=matrix.m[x];}
}

void Viewport(GLint x,GLint y,GLsizei w,GLsizei h)
{
	Initialize();
	int pNew[4]={x,y,w,h};
	memcpy(g.sState.pViewport,pNew,sizeof(pNew));
}

void Scissor(GLint x,GLint y,GLsizei w,GLsizei h)
{
	Initialize();
	// Negative sizes are an error, OpenGL keeps the old box.
	if(w<0 || h<0){return;}
	int pNew[4]={x,y,w,h};
	memcpy(g.sState.pScissor,pNew,sizeof(pNew));
}

void BlendFunc(GLenum eSource,GLenum eTarget){g.sState.eBlendSource=eSource;g.sState.eBlendTarget=eTarget;}
void DepthFunc(GLenum eFunction){g.sState.eDepthFunction=eFunction;}
void DepthMask(GLboolean bWrite){g.sState.bDepthMask=(bWrite!=0);}
void PolygonMode(GLenum,GLenum eMode){g.sState.bOutlines=(eMode==GL_LINE);}
void PointSize(GLfloat fSize){g.sState.fPointSize=fSize;}

void Clear(GLbitfield nMask)
{
	FlushBatch();
	ApplyState(g.sState,true);
	glClear(nMask);
}

void ReadPixels(GLint x,GLint y,GLsizei w,GLsizei h,GLenum eFormat,GLenum eType,void *pPixels)
{
	FlushBatch();
	glReadPixels(x,y,w,h,eFormat,eType,pPixels);
}

void Flush(){FlushBatch();}
void Finish(){FlushBatch();glFinish();}

////////////////////////////////////////////////////////////////////////////////
// Matrices

void MatrixMode(GLenum eMode){g.sState.eMatrixMode=eMode;}

void LoadIdentity()
{
	static const SMatrix identity;
	CurrentStack().back()=identity;
}

void LoadMatrixd(const GLdouble *pMatrix)
{
	SMatrix &matrix=ChangeMatrix();
	for(int x=0;x<16;x++){matrix.m[x]=(float)pMatrix[x];}
}

void MultMatrixd(const GLdouble *pMatrix)
{
	float pOther[16];
	for(int x=0;x<16;x++){pOther[x]=(float)pMatrix[x];}
	SMatrix &matrix=ChangeMatrix();
	MultiplyMatrices(matrix.m,pOther,matrix.m);
}

void PushMatrix()
{
	std::vector<SMatrix> &vStack=CurrentStack();
	SMatrix matrix=vStack.back();
	vStack.push_back(matrix);
}

void PopMatrix()
{
	std::vector<SMatrix> &vStack=CurrentStack();
	if(vStack.size()>1){vStack.pop_back();}
}

void Translated(GLdouble dX,GLdouble dY,GLdouble dZ)
{
	float x=(float)dX,y=(float)dY,z=(float)dZ;
	float *m=ChangeMatrix().m;
	for(int r=0;r<4;r++){m[12+r]+=m[r]*x+m[4+r]*y+m[8+r]*z;}
}

void Rotated(GLdouble dAngle,GLdouble x,GLdouble y,GLdouble z)
{
	double dLength=sqrt(x*x+y*y+z*z);
	if(dAngle==0 || dLength==0){return;}
	x/=dLength;
	y/=dLength;
	z/=dLength;
	double s=sin(dAngle*M_PI/180.0),c=cos(dAngle*M_PI/180.0),n=1.0-c;
	double pRotation[16]=
	{
		x*x*n+c  ,y*x*n+z*s,x*z*n-y*s,0,
		x*y*n-z*s,y*y*n+c  ,y*z*n+x*s,0,
		x*z*n+y*s,y*z*n-x*s,z*z*n+c  ,0,
		0        ,0        ,0        ,1
	};
	MultMatrixd(pRotation);
}

void Ortho(GLdouble dLeft,GLdouble dRight,GLdouble dBottom,GLdouble dTop,GLdouble dNear,GLdouble dFar)
{
	double pMatrix[16]={0};
	pMatrix[0]=2.0/(dRight-dLeft);
	pMatrix[5]=2.0/(dTop-dBottom);
	pMatrix[10]=-2.0/(dFar-dNear);
	pMatrix[12]=-(dRight+dLeft)/(dRight-dLeft);
	pMatrix[13]=-(dTop+dBottom)/(dTop-dBottom);
	pMatrix[14]=-(dFar+dNear)/(dFar-dNear);
	pMatrix[15]=1;
	MultMatrixd(pMatrix);
}

////////////////////////////////////////////////////////////////////////////////
// Lights

void Materialf(GLenum,GLenum eName,GLfloat fValue){if(eName==GL_SHININESS){g.fShininess=fValue;}}
void Materialfv(GLenum,GLenum eName,const GLfloat *pfValues){if(eName==GL_SPECULAR){memcpy(g.pSpecular,pfValues,sizeof(g.pSpecular));}}
void LightModelfv(GLenum eName,const GLfloat *pfValues){if(eName==GL_LIGHT_MODEL_AMBIENT){memcpy(g.pLightModel,pfValues,sizeof(g.pLightModel));}}
void Fogf(GLenum,GLfloat){}
void Fogfv(GLenum eName,const GLfloat *pfValues)
{
	// The game's color has three values only.
	if(eName==GL_FOG_COLOR){memcpy(g.pFogColor,pfValues,3*sizeof(float));g.pFogColor[3]=1;}
}

static void SetLightValue(int nLight,int nVector,int nFirst,const float *pfValues,int nCount)
{
	if(nLight<0 || nLight>=MAX_LIGHTS){return;}
	float *pCurrent=g.pLights+(nLight*LIGHT_VECTORS+nVector)*4+nFirst;
	if(UpdateValue(pCurrent,pfValues,nCount)){g.nLightsVersion++;}
}

void Lightf(GLenum eLight,GLenum eName,GLfloat fValue)
{
	if(eName==GL_CONSTANT_ATTENUATION){SetLightValue(eLight-GL_LIGHT0,5,0,&fValue,1);}
	else if(eName==GL_LINEAR_ATTENUATION){SetLightValue(eLight-GL_LIGHT0,5,1,&fValue,1);}
	else if(eName==GL_QUADRATIC_ATTENUATION){SetLightValue(eLight-GL_LIGHT0,5,2,&fValue,1);}
}

void Lightfv(GLenum eLight,GLenum eName,const GLfloat *pfValues)
{
	int nLight=eLight-GL_LIGHT0;
	if(eName==GL_AMBIENT){SetLightValue(nLight,0,0,pfValues,4);}
	else if(eName==GL_DIFFUSE){SetLightValue(nLight,1,0,pfValues,4);}
	else if(eName==GL_SPECULAR){SetLightValue(nLight,2,0,pfValues,4);}
	else if(eName==GL_POSITION)
	{
		// To eye space. The half vector is the middle between the light and the viewer.
		const float *m=g.vModelView.back().m;
		float pPosition[4],pHalf[4]={0};
		for(int r=0;r<4;r++){pPosition[r]=m[r]*pfValues[0]+m[4+r]*pfValues[1]+m[8+r]*pfValues[2]+m[12+r]*pfValues[3];}
		float fLength=sqrtf(pPosition[0]*pPosition[0]+pPosition[1]*pPosition[1]+pPosition[2]*pPosition[2]);
		if(fLength>0){for(int x=0;x<3;x++){pHalf[x]=pPosition[x]/fLength;}}
		pHalf[2]+=1;
		fLength=sqrtf(pHalf[0]*pHalf[0]+pHalf[1]*pHalf[1]+pHalf[2]*pHalf[2]);
		if(fLength>0){for(int x=0;x<3;x++){pHalf[x]/=fLength;}}
		SetLightValue(nLight,3,0,pPosition,4);
		SetLightValue(nLight,4,0,pHalf,4);
	}
}

////////////////////////////////////////////////////////////////////////////////
// Textures

void ActiveTexture(GLenum eTexture){g.sState.nActiveUnit=eTexture-GL_TEXTURE0;}
void BindTexture(GLenum,GLuint nTexture){g.sState.pnTextures[g.sState.nActiveUnit]=nTexture;}

void DeleteTextures(GLsizei nCount,const GLuint *pnTextures)
{
	FlushBatch();
	for(int x=0;x<nCount;x++)
	{
		for(int y=0;y<TEXTURE_UNITS;y++)
		{
			if(g.sState.pnTextures[y]==pnTextures[x]){g.sState.pnTextures[y]=0;}
			if(g.sApplied.pnTextures[y]==pnTextures[x]){g.sApplied.pnTextures[y]=0;}
		}
	}
	glDeleteTextures(nCount,pnTextures);
}

void TexParameteri(GLenum eTarget,GLenum eName,GLint nValue)
{
	if(eName==GL_GENERATE_MIPMAP || eName==GL_DEPTH_TEXTURE_MODE){return;}
	PrepareTextureChange();
	glTexParameteri(eTarget,eName,nValue==GL_CLAMP?GL_CLAMP_TO_EDGE:nValue);
}

void TexImage2D(GLenum eTarget,GLint nLevel,GLint nInternalFormat,GLsizei w,GLsizei h,GLint nBorder,GLenum eFormat,GLenum eType,const void *pPixels)
{
	PrepareTextureChange();
	if(nInternalFormat==GL_DEPTH_COMPONENT){nInternalFormat=GL_DEPTH_COMPONENT24;eType=GL_UNSIGNED_INT;}
	glTexImage2D(eTarget,nLevel,nInternalFormat,w,h,nBorder,eFormat,eType,pPixels);
}

void GenerateMipmap(GLenum eTarget)
{
	PrepareTextureChange();
	glGenerateMipmap(eTarget);
}

void CopyTexSubImage2D(GLenum eTarget,GLint nLevel,GLint nX,GLint nY,GLint x,GLint y,GLsizei w,GLsizei h)
{
	PrepareTextureChange();
	glCopyTexSubImage2D(eTarget,nLevel,nX,nY,x,y,w,h);
}

void BindFramebuffer(GLenum eTarget,GLuint nFrameBuffer)
{
	FlushBatch();
	glBindFramebuffer(eTarget,nFrameBuffer);
}

////////////////////////////////////////////////////////////////////////////////
// Shaders

GLuint CreateShader(GLenum eType)
{
	GLuint nShader=glCreateShader(eType);
	g.mShaderTypes[nShader]=eType;
	return nShader;
}

void ShaderSource(GLuint nShader,GLsizei nCount,const GLchar *const *ppSources,const GLint *pnLengths)
{
	std::string sSource;
	for(int x=0;x<nCount;x++)
	{
		if(pnLengths && pnLengths[x]>=0){sSource.append(ppSources[x],pnLengths[x]);}
		else{sSource.append(ppSources[x]);}
	}
	sSource=ConvertShader(g.mShaderTypes[nShader],sSource);
	const char *pSource=sSource.c_str();
	glShaderSource(nShader,1,&pSource,NULL);
}

void LinkProgram(GLuint nProgram)
{
	glLinkProgram(nProgram);
	FindLocations(nProgram);
}

void DeleteProgram(GLuint nProgram)
{
	if(g.nProgram==nProgram){g.nProgram=0;}
	if(g.nAppliedProgram==nProgram){ApplyProgram(0);}
	g.mPrograms.erase(nProgram);
	glDeleteProgram(nProgram);
}

void UseProgram(GLuint nProgram)
{
	g.nProgram=nProgram;
	// The game sets uniforms now.
	if(nProgram){FlushBatch();ApplyProgram(nProgram);}
}

////////////////////////////////////////////////////////////////////////////////
// Buffers and arrays

void BindBuffer(GLenum eTarget,GLuint nBuffer)
{
	if(eTarget==GL_ARRAY_BUFFER){g.nArrayBuffer=nBuffer;}
	else{g.nIndexBuffer=nBuffer;}
}

void BufferData(GLenum eTarget,GLsizeiptr nSize,const void *pData,GLenum eUsage)
{
	FlushBatch();
	ApplyVertexArray(0);
	glBindBuffer(eTarget,eTarget==GL_ARRAY_BUFFER?g.nArrayBuffer:g.nIndexBuffer);
	glBufferData(eTarget,nSize,pData,eUsage);
}

void DeleteBuffers(GLsizei nCount,const GLuint *pnBuffers)
{
	for(int x=0;x<nCount;x++)
	{
		std::unordered_map<GLuint,std::vector<SVertexArray> >::iterator i=g.mVertexArrays.find(pnBuffers[x]);
		if(i==g.mVertexArrays.end()){continue;}
		ApplyVertexArray(0);
		for(size_t y=0;y<i->second.size();y++){glDeleteVertexArrays(1,&i->second[y].nVertexArray);}
		g.mVertexArrays.erase(i);
	}
	glDeleteBuffers(nCount,pnBuffers);
}

void ClientActiveTexture(GLenum eTexture){g.nClientUnit=eTexture-GL_TEXTURE0;}
void EnableClientState(GLenum eArray){g.pArrays[GetAttribute(eArray)].bEnabled=true;}
void DisableClientState(GLenum eArray){g.pArrays[GetAttribute(eArray)].bEnabled=false;}
void VertexPointer(GLint nSize,GLenum,GLsizei nStride,const void *pPointer){SetPointer(0,nSize,nStride,pPointer);}
void NormalPointer(GLenum,GLsizei nStride,const void *pPointer){SetPointer(1,3,nStride,pPointer);}
void ColorPointer(GLint nSize,GLenum,GLsizei nStride,const void *pPointer){SetPointer(2,nSize,nStride,pPointer);}
void TexCoordPointer(GLint nSize,GLenum,GLsizei nStride,const void *pPointer){SetPointer(3+g.nClientUnit,nSize,nStride,pPointer);}

// From client memory: vertex, color and the first texture coordinates.
void DrawArrays(GLenum eMode,GLint nFirst,GLsizei nCount)
{
	if(nCount<=0){return;}
	const SArray &vertex=g.pArrays[0];
	const SArray &color=g.pArrays[2];
	const SArray &texture=g.pArrays[3];
	g.vStream.resize(nCount);
	for(int x=0;x<nCount;x++)
	{
		SVertex *pVertex=&g.vStream[x];
		const float *pSource=(const float*)(vertex.pPointer+vertex.nStride*(nFirst+x));
		pVertex->x=pSource[0];
		pVertex->y=pSource[1];
		pVertex->z=pSource[2];
		pSource=color.bEnabled?(const float*)(color.pPointer+color.nStride*(nFirst+x)):g.sState.pColor;
		for(int c=0;c<4;c++){pVertex->pColor[c]=ColorToByte(pSource[c]);}
		pVertex->s=pVertex->t=0;
		if(texture.bEnabled)
		{
			pSource=(const float*)(texture.pPointer+texture.nStride*(nFirst+x));
			pVertex->s=pSource[0];
			pVertex->t=pSource[1];
		}
	}
	PrepareDraw(eMode==GL_POINTS);
	DrawStream(eMode==GL_QUADS?ePrimitive_Quads:(eMode==GL_LINES?ePrimitive_Lines:(eMode==GL_POINTS?ePrimitive_Points:ePrimitive_Triangles)),g.vStream);
}

// From buffers only
void DrawElements(GLenum eMode,GLsizei nCount,GLenum eType,const void *pIndices)
{
	PrepareDraw(false);

	unsigned int nEnabled=0;
	for(int x=0;x<MAX_ATTRIBUTES;x++){if(g.pArrays[x].bEnabled){nEnabled|=1<<x;}}
	std::vector<SVertexArray> &vArrays=g.mVertexArrays[g.pArrays[0].nBuffer];
	SVertexArray *pArray=NULL;
	for(size_t x=0;x<vArrays.size() && !pArray;x++)
	{
		if(vArrays[x].nEnabled!=nEnabled || vArrays[x].nIndexBuffer!=g.nIndexBuffer){continue;}
		pArray=&vArrays[x];
		for(int y=0;y<MAX_ATTRIBUTES;y++)
		{
			if(g.pArrays[y].bEnabled && g.pArrays[y].pPointer!=pArray->ppPointers[y]){pArray=NULL;break;}
		}
	}
	if(pArray)
	{
		ApplyVertexArray(pArray->nVertexArray);
	}
	else
	{
		SVertexArray array;
		memset(&array,0,sizeof(array));
		array.nEnabled=nEnabled;
		array.nIndexBuffer=g.nIndexBuffer;
		glGenVertexArrays(1,&array.nVertexArray);
		ApplyVertexArray(array.nVertexArray);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,g.nIndexBuffer);
		for(int x=0;x<MAX_ATTRIBUTES;x++)
		{
			const SArray &source=g.pArrays[x];
			if(!source.bEnabled){continue;}
			array.ppPointers[x]=source.pPointer;
			glBindBuffer(GL_ARRAY_BUFFER,source.nBuffer);
			glVertexAttribPointer(x,source.nSize,GL_FLOAT,GL_FALSE,source.nStride,source.pPointer);
			glEnableVertexAttribArray(x);
		}
		vArrays.push_back(array);
	}
	if(!(nEnabled&(1<<2))){glVertexAttrib4fv(2,g.sState.pColor);}
	g.nDrawCalls++;
	glDrawElements(eMode,nCount,eType,pIndices);
}

////////////////////////////////////////////////////////////////////////////////
// Immediate mode

void Begin(GLenum eMode){g.eBeginMode=eMode;g.vBlock.clear();}
void Color(double r,double dG,double b,double a)
{
	g.sState.pColor[0]=(float)r;
	g.sState.pColor[1]=(float)dG;
	g.sState.pColor[2]=(float)b;
	g.sState.pColor[3]=(float)a;
}
void TexCoord(double s,double t){g.sVertex.s=(float)s;g.sVertex.t=(float)t;}
void Vertex(double x,double y,double z)
{
	g.sVertex.x=(float)x;
	g.sVertex.y=(float)y;
	g.sVertex.z=(float)z;
	for(int c=0;c<4;c++){g.sVertex.pColor[c]=ColorToByte(g.sState.pColor[c]);}
	g.vBlock.push_back(g.sVertex);
}

void End()
{
	size_t nCount=g.vBlock.size();
	if(nCount==0){return;}

	// Other primitives than the basic ones are converted.
	EPrimitive ePrimitive=ePrimitive_Triangles;
	const SVertex *pVertices=&g.vBlock[0];
	std::vector<SVertex> &vConverted=g.vStream;
	bool bConverted=false;
	vConverted.clear();
	if(g.eBeginMode==GL_LINES){ePrimitive=ePrimitive_Lines;}
	else if(g.eBeginMode==GL_POINTS){ePrimitive=ePrimitive_Points;}
	else if(g.eBeginMode==GL_LINE_LOOP || (g.sState.bOutlines && g.eBeginMode==GL_POLYGON))
	{
		ePrimitive=ePrimitive_Lines;
		bConverted=true;
		for(size_t x=0;x<nCount;x++){vConverted.push_back(pVertices[x]);vConverted.push_back(pVertices[(x+1)%nCount]);}
	}
	else if(g.eBeginMode==GL_QUADS && g.sState.bOutlines)
	{
		ePrimitive=ePrimitive_Lines;
		bConverted=true;
		for(size_t x=0;x<nCount;x++){vConverted.push_back(pVertices[x]);vConverted.push_back(pVertices[(x&~3)+((x+1)&3)]);}
	}
	else if(g.eBeginMode==GL_QUADS){ePrimitive=ePrimitive_Quads;}
	else if(g.eBeginMode==GL_POLYGON)
	{
		bConverted=true;
		for(size_t x=2;x<nCount;x++){vConverted.push_back(pVertices[0]);vConverted.push_back(pVertices[x-1]);vConverted.push_back(pVertices[x]);}
	}
	std::vector<SVertex> &vVertices=bConverted?vConverted:g.vBlock;
	if(vVertices.empty()){return;}

	if(g.nProgram || ePrimitive==ePrimitive_Points)
	{
		PrepareDraw(ePrimitive==ePrimitive_Points);
		DrawStream(ePrimitive,vVertices);
		return;
	}

	if(!g.sBatch.vVertices.empty() &&
		(g.sBatch.ePrimitive!=ePrimitive || g.sBatch.mProjection.nVersion!=g.vProjection.back().nVersion ||
		 g.sBatch.vVertices.size()+vVertices.size()>(size_t)MAX_QUADS*4 || !IsSameForBatch(g.sBatch.sState,g.sState)))
	{
		FlushBatch();
	}
	if(g.sBatch.vVertices.empty())
	{
		g.sBatch.ePrimitive=ePrimitive;
		g.sBatch.sState=g.sState;
		g.sBatch.mProjection=g.vProjection.back();
	}
	const float *m=g.vModelView.back().m;
	for(size_t x=0;x<vVertices.size();x++)
	{
		SVertex vertex=vVertices[x];
		vertex.x=m[0]*vVertices[x].x+m[4]*vVertices[x].y+m[8]*vVertices[x].z+m[12];
		vertex.y=m[1]*vVertices[x].x+m[5]*vVertices[x].y+m[9]*vVertices[x].z+m[13];
		vertex.z=m[2]*vVertices[x].x+m[6]*vVertices[x].y+m[10]*vVertices[x].z+m[14];
		g.sBatch.vVertices.push_back(vertex);
	}
}

unsigned int TakeDrawCallCount()
{
	unsigned int nResult=g.nDrawCalls;
	g.nDrawCalls=0;
	return nResult;
}

} // namespace gles
