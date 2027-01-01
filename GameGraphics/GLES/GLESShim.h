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

// OpenGL 1.x/2.x on top of WebGL 2, for the web version only.
// The idea is based on the shim of AstroMenace's web version.
//
// This is no general emulation, it has what the game uses:
// - Matrix stacks, lights, material and fog color, as uniforms of the game's shaders.
// - Without a shader: color and one texture. This is the whole interface.
// - glBegin()/glEnd() and client arrays. Neighbouring glBegin() blocks with
//   the same state become one draw call.
// - Nothing is sent to WebGL before something is drawn, and then only changes.
//
// Not supported, as the game doesn't need it: lighting, fog and shadows without
// shaders, shadow maps, line stipple, selection and display lists.

#pragma once

#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>

namespace gles
{
	void Enable(GLenum eCap);
	void Disable(GLenum eCap);
	void PushAttrib(GLbitfield nMask);
	void PopAttrib();
	void GetBooleanv(GLenum eName,GLboolean *pbValues);
	void GetIntegerv(GLenum eName,GLint *pnValues);
	void GetDoublev(GLenum eName,GLdouble *pdValues);
	void Viewport(GLint x,GLint y,GLsizei w,GLsizei h);
	void Scissor(GLint x,GLint y,GLsizei w,GLsizei h);
	void BlendFunc(GLenum eSource,GLenum eTarget);
	void DepthFunc(GLenum eFunction);
	void DepthMask(GLboolean bWrite);
	void PolygonMode(GLenum eFace,GLenum eMode);
	void PointSize(GLfloat fSize);
	void Clear(GLbitfield nMask);
	void ReadPixels(GLint x,GLint y,GLsizei w,GLsizei h,GLenum eFormat,GLenum eType,void *pPixels);
	void Flush();
	void Finish();

	void MatrixMode(GLenum eMode);
	void LoadIdentity();
	void LoadMatrixd(const GLdouble *pMatrix);
	void MultMatrixd(const GLdouble *pMatrix);
	void PushMatrix();
	void PopMatrix();
	void Translated(GLdouble x,GLdouble y,GLdouble z);
	void Rotated(GLdouble dAngle,GLdouble x,GLdouble y,GLdouble z);
	void Ortho(GLdouble dLeft,GLdouble dRight,GLdouble dBottom,GLdouble dTop,GLdouble dNear,GLdouble dFar);

	void Materialf(GLenum eFace,GLenum eName,GLfloat fValue);
	void Materialfv(GLenum eFace,GLenum eName,const GLfloat *pfValues);
	void LightModelfv(GLenum eName,const GLfloat *pfValues);
	void Lightf(GLenum eLight,GLenum eName,GLfloat fValue);
	void Lightfv(GLenum eLight,GLenum eName,const GLfloat *pfValues);
	void Fogf(GLenum eName,GLfloat fValue);
	void Fogfv(GLenum eName,const GLfloat *pfValues);

	void ActiveTexture(GLenum eTexture);
	void BindTexture(GLenum eTarget,GLuint nTexture);
	void DeleteTextures(GLsizei nCount,const GLuint *pnTextures);
	void TexParameteri(GLenum eTarget,GLenum eName,GLint nValue);
	void TexImage2D(GLenum eTarget,GLint nLevel,GLint nInternalFormat,GLsizei w,GLsizei h,GLint nBorder,GLenum eFormat,GLenum eType,const void *pPixels);
	void GenerateMipmap(GLenum eTarget);
	void CopyTexSubImage2D(GLenum eTarget,GLint nLevel,GLint nX,GLint nY,GLint x,GLint y,GLsizei w,GLsizei h);
	void BindFramebuffer(GLenum eTarget,GLuint nFrameBuffer);

	void BindBuffer(GLenum eTarget,GLuint nBuffer);
	void BufferData(GLenum eTarget,GLsizeiptr nSize,const void *pData,GLenum eUsage);
	void DeleteBuffers(GLsizei nCount,const GLuint *pnBuffers);

	GLuint CreateShader(GLenum eType);
	void ShaderSource(GLuint nShader,GLsizei nCount,const GLchar *const *ppSources,const GLint *pnLengths);
	void LinkProgram(GLuint nProgram);
	void DeleteProgram(GLuint nProgram);
	void UseProgram(GLuint nProgram);

	void ClientActiveTexture(GLenum eTexture);
	void EnableClientState(GLenum eArray);
	void DisableClientState(GLenum eArray);
	void VertexPointer(GLint nSize,GLenum eType,GLsizei nStride,const void *pPointer);
	void NormalPointer(GLenum eType,GLsizei nStride,const void *pPointer);
	void ColorPointer(GLint nSize,GLenum eType,GLsizei nStride,const void *pPointer);
	void TexCoordPointer(GLint nSize,GLenum eType,GLsizei nStride,const void *pPointer);
	void DrawArrays(GLenum eMode,GLint nFirst,GLsizei nCount);
	void DrawElements(GLenum eMode,GLsizei nCount,GLenum eType,const void *pIndices);

	void Begin(GLenum eMode);
	void End();
	void Color(double r,double g,double b,double a);
	void TexCoord(double s,double t);
	void Vertex(double x,double y,double z);

	// Draw calls since the last call, for measurements.
	unsigned int TakeDrawCallCount();
}

#ifndef GLES_SHIM_IMPLEMENTATION

#define glEnable gles::Enable
#define glDisable gles::Disable
#define glPushAttrib gles::PushAttrib
#define glPopAttrib gles::PopAttrib
#define glGetBooleanv gles::GetBooleanv
#define glGetIntegerv gles::GetIntegerv
#define glGetDoublev gles::GetDoublev
#define glViewport gles::Viewport
#define glScissor gles::Scissor
#define glBlendFunc gles::BlendFunc
#define glDepthFunc gles::DepthFunc
#define glDepthMask gles::DepthMask
#define glPolygonMode gles::PolygonMode
#define glPointSize gles::PointSize
#define glClear gles::Clear
#define glReadPixels gles::ReadPixels
#define glFlush gles::Flush
#define glFinish gles::Finish

#define glMatrixMode gles::MatrixMode
#define glLoadIdentity gles::LoadIdentity
#define glLoadMatrixd gles::LoadMatrixd
#define glMultMatrixd gles::MultMatrixd
#define glPushMatrix gles::PushMatrix
#define glPopMatrix gles::PopMatrix
#define glTranslated gles::Translated
#define glRotated gles::Rotated
#define glOrtho gles::Ortho

#define glMaterialf gles::Materialf
#define glMaterialfv gles::Materialfv
#define glLightModelfv gles::LightModelfv
#define glLightf gles::Lightf
#define glLightfv gles::Lightfv
#define glFogf gles::Fogf
#define glFogfv gles::Fogfv

#define glActiveTexture gles::ActiveTexture
#define glBindTexture gles::BindTexture
#define glDeleteTextures gles::DeleteTextures
#define glTexParameteri gles::TexParameteri
#define glTexParameterf gles::TexParameteri
#define glTexImage2D gles::TexImage2D
#define glGenerateMipmapEXT gles::GenerateMipmap
#define glCopyTexSubImage2D gles::CopyTexSubImage2D
#define glBindFramebufferEXT gles::BindFramebuffer
#define glGenFramebuffersEXT glGenFramebuffers
#define glDeleteFramebuffersEXT glDeleteFramebuffers
#define glCheckFramebufferStatusEXT glCheckFramebufferStatus
#define glFramebufferTexture2DEXT glFramebufferTexture2D
#define glFramebufferRenderbufferEXT glFramebufferRenderbuffer
#define glGenRenderbuffersEXT glGenRenderbuffers
#define glDeleteRenderbuffersEXT glDeleteRenderbuffers
#define glBindRenderbufferEXT glBindRenderbuffer
#define glRenderbufferStorageEXT glRenderbufferStorage

#define glBindBuffer gles::BindBuffer
#define glBufferData gles::BufferData
#define glDeleteBuffers gles::DeleteBuffers

#define glCreateShader gles::CreateShader
#define glShaderSource gles::ShaderSource
#define glLinkProgram gles::LinkProgram
#define glDeleteProgram gles::DeleteProgram
#define glUseProgram gles::UseProgram

#define glClientActiveTextureARB gles::ClientActiveTexture
#define glEnableClientState gles::EnableClientState
#define glDisableClientState gles::DisableClientState
#define glVertexPointer gles::VertexPointer
#define glNormalPointer gles::NormalPointer
#define glColorPointer gles::ColorPointer
#define glTexCoordPointer gles::TexCoordPointer
#define glDrawArrays gles::DrawArrays
#define glDrawElements gles::DrawElements

#define glBegin gles::Begin
#define glEnd gles::End
#define glColor3d(r,g,b) gles::Color(r,g,b,1)
#define glColor4d gles::Color
#define glTexCoord2f gles::TexCoord
#define glTexCoord2d gles::TexCoord
#define glVertex2d(x,y) gles::Vertex(x,y,0)
#define glVertex3d gles::Vertex
#define glVertex3dv(v) GLESVertex(v)
inline void GLESVertex(const double *v){gles::Vertex(v[0],v[1],v[2]);}

// Not important here
#define glHint(...) ((void)0)
#define glLineStipple(...) ((void)0)
#define glLightModeli(...) ((void)0)
#define glColorMaterial(...) ((void)0)
#define glTexEnvi(...) ((void)0)
#define glTexEnvfv(...) ((void)0)
#define glTexGeni(...) ((void)0)
#define glTexGendv(...) ((void)0)
#define glDrawBuffer(...) ((void)0)
// Only the editors select objects by mouse
#define glSelectBuffer(...) ((void)0)
#define glRenderMode(...) (0)
#define glInitNames() ((void)0)
#define glPushName(...) ((void)0)
#define glPopName() ((void)0)

#endif
