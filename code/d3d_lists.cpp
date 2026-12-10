/***************************************************************************
* Copyright( C ) 2011-2016, Crystice Softworks.
* 
* This file is part of QindieGL source code.
* Please note that QindieGL is not driver, it's emulator.
* 
* QindieGL source code is free software; you can redistribute it and/or 
* modify it under the terms of the GNU General Public License as 
* published by the Free Software Foundation; either version 2 of 
* the License, or( at your option ) any later version.
* 
* QindieGL source code is distributed in the hope that it will be 
* useful, but WITHOUT ANY WARRANTY; without even the implied 
* warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. 
* See the GNU General Public License for more details.
* 
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software 
* Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
***************************************************************************/
#include "d3d_wrapper.hpp"
#include "d3d_global.hpp"
#include "d3d_state.hpp"
#include "d3d_utils.hpp"
#include "d3d_lists.hpp"

// Forward declarations for GL functions called during display list playback
OPENGL_API void WINAPI glBegin(GLenum mode);
OPENGL_API void WINAPI glEnd(void);
OPENGL_API void WINAPI glVertex2f(GLfloat x, GLfloat y);
OPENGL_API void WINAPI glVertex3f(GLfloat x, GLfloat y, GLfloat z);
OPENGL_API void WINAPI glVertex4f(GLfloat x, GLfloat y, GLfloat z, GLfloat w);
OPENGL_API void WINAPI glNormal3f(GLfloat nx, GLfloat ny, GLfloat nz);
OPENGL_API void WINAPI glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
OPENGL_API void WINAPI glTexCoord4f(GLfloat s, GLfloat t, GLfloat r, GLfloat q);
OPENGL_API void WINAPI glEnable(GLenum cap);
OPENGL_API void WINAPI glDisable(GLenum cap);
OPENGL_API void WINAPI glBindTexture(GLenum target, GLuint texture);
OPENGL_API void WINAPI glTexEnvi(GLenum target, GLenum pname, GLint param);
OPENGL_API void WINAPI glTexEnvf(GLenum target, GLenum pname, GLfloat param);
OPENGL_API void WINAPI glTexParameteri(GLenum target, GLenum pname, GLint param);
OPENGL_API void WINAPI glTexParameterf(GLenum target, GLenum pname, GLfloat param);
OPENGL_API void WINAPI glMatrixMode(GLenum mode);
OPENGL_API void WINAPI glLoadIdentity(void);
OPENGL_API void WINAPI glLoadMatrixf(const GLfloat *m);
OPENGL_API void WINAPI glMultMatrixf(const GLfloat *m);
OPENGL_API void WINAPI glPushMatrix(void);
OPENGL_API void WINAPI glPopMatrix(void);
OPENGL_API void WINAPI glTranslatef(GLfloat x, GLfloat y, GLfloat z);
OPENGL_API void WINAPI glRotatef(GLfloat angle, GLfloat x, GLfloat y, GLfloat z);
OPENGL_API void WINAPI glScalef(GLfloat x, GLfloat y, GLfloat z);
OPENGL_API void WINAPI glOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar);
OPENGL_API void WINAPI glFrustum(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar);
OPENGL_API void WINAPI glClear(GLbitfield mask);
OPENGL_API void WINAPI glClearColor(GLclampf r, GLclampf g, GLclampf b, GLclampf a);
OPENGL_API void WINAPI glClearDepth(GLclampd depth);
OPENGL_API void WINAPI glDepthFunc(GLenum func);
OPENGL_API void WINAPI glDepthMask(GLboolean flag);
OPENGL_API void WINAPI glDepthRange(GLclampd zNear, GLclampd zFar);
OPENGL_API void WINAPI glBlendFunc(GLenum sfactor, GLenum dfactor);
OPENGL_API void WINAPI glAlphaFunc(GLenum func, GLclampf ref);
OPENGL_API void WINAPI glShadeModel(GLenum mode);
OPENGL_API void WINAPI glCullFace(GLenum mode);
OPENGL_API void WINAPI glFrontFace(GLenum mode);
OPENGL_API void WINAPI glPolygonMode(GLenum face, GLenum mode);
OPENGL_API void WINAPI glPolygonOffset(GLfloat factor, GLfloat units);
OPENGL_API void WINAPI glLightfv(GLenum light, GLenum pname, const GLfloat *params);
OPENGL_API void WINAPI glLightf(GLenum light, GLenum pname, GLfloat param);
OPENGL_API void WINAPI glLightModelfv(GLenum pname, const GLfloat *params);
OPENGL_API void WINAPI glLightModelf(GLenum pname, GLfloat param);
OPENGL_API void WINAPI glMaterialfv(GLenum face, GLenum pname, const GLfloat *params);
OPENGL_API void WINAPI glMaterialf(GLenum face, GLenum pname, GLfloat param);
OPENGL_API void WINAPI glColorMaterial(GLenum face, GLenum mode);
OPENGL_API void WINAPI glViewport(GLint x, GLint y, GLsizei width, GLsizei height);
OPENGL_API void WINAPI glScissor(GLint x, GLint y, GLsizei width, GLsizei height);
OPENGL_API void WINAPI glLineWidth(GLfloat width);
OPENGL_API void WINAPI glPointSize(GLfloat size);
OPENGL_API void WINAPI glStencilFunc(GLenum func, GLint ref, GLuint mask);
OPENGL_API void WINAPI glStencilOp(GLenum fail, GLenum zfail, GLenum zpass);
OPENGL_API void WINAPI glStencilMask(GLuint mask);
OPENGL_API void WINAPI glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a);
OPENGL_API void WINAPI glFogf(GLenum pname, GLfloat param);
OPENGL_API void WINAPI glFogfv(GLenum pname, const GLfloat *params);
OPENGL_API void WINAPI glFogi(GLenum pname, GLint param);
OPENGL_API void WINAPI glClipPlane(GLenum plane, const GLdouble *equation);
OPENGL_API void WINAPI glTexGeni(GLenum coord, GLenum pname, GLint param);
OPENGL_API void WINAPI glTexGenfv(GLenum coord, GLenum pname, const GLfloat *params);
OPENGL_API void WINAPI glPushAttrib(GLbitfield mask);
OPENGL_API void WINAPI glPopAttrib(void);
OPENGL_API void WINAPI glRectf(GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2);
OPENGL_API void WINAPI glMultiTexCoord4f(GLenum target, GLfloat s, GLfloat t, GLfloat r, GLfloat q);
OPENGL_API void WINAPI glSecondaryColor3f(GLfloat r, GLfloat g, GLfloat b);
OPENGL_API void WINAPI glActiveTexture(GLenum texture);

//==================================================================================
// Display Lists
//==================================================================================

D3DListManager *g_pListManager = nullptr;

D3DListManager::D3DListManager()
{
	m_maxLists = IMPL_MAX_DISPLAY_LISTS;
	m_lists = (D3DDisplayList*)UTIL_Alloc( m_maxLists * sizeof(D3DDisplayList) );
	m_listBase = 0;
	m_currentList = 0;
	m_recordMode = GL_COMPILE;
	m_recording = false;
	m_executing = 0;
	m_nextFreeId = 1;
}

D3DListManager::~D3DListManager()
{
	for (int i = 0; i < m_maxLists; ++i) {
		if (m_lists[i].entries) {
			UTIL_Free(m_lists[i].entries);
			m_lists[i].entries = nullptr;
		}
	}
	UTIL_Free(m_lists);
}

GLuint D3DListManager::GenLists( GLsizei range )
{
	if (range <= 0) return 0;

	// Find a contiguous block of unused list IDs
	for (GLuint base = m_nextFreeId; base + (GLuint)range <= (GLuint)m_maxLists; ++base) {
		bool found = true;
		for (GLsizei j = 0; j < range; ++j) {
			if (m_lists[base + j].valid) {
				found = false;
				break;
			}
		}
		if (found) {
			// Reserve them
			for (GLsizei j = 0; j < range; ++j) {
				m_lists[base + j].valid = true;
				m_lists[base + j].entries = nullptr;
				m_lists[base + j].count = 0;
				m_lists[base + j].capacity = 0;
			}
			if (base + range >= m_nextFreeId)
				m_nextFreeId = base + range;
			return base;
		}
	}
	logPrintf("WARNING: glGenLists: no free list IDs for range %d\n", range);
	return 0;
}

void D3DListManager::DeleteLists( GLuint list, GLsizei range )
{
	for (GLsizei i = 0; i < range; ++i) {
		GLuint id = list + i;
		if (id > 0 && id < (GLuint)m_maxLists) {
			if (m_lists[id].entries) {
				UTIL_Free(m_lists[id].entries);
				m_lists[id].entries = nullptr;
			}
			m_lists[id].count = 0;
			m_lists[id].capacity = 0;
			m_lists[id].valid = false;
		}
	}
}

GLboolean D3DListManager::IsList( GLuint list )
{
	if (list > 0 && list < (GLuint)m_maxLists && m_lists[list].valid)
		return GL_TRUE;
	return GL_FALSE;
}

void D3DListManager::NewList( GLuint list, GLenum mode )
{
	if (m_recording) {
		logPrintf("WARNING: glNewList called while already recording\n");
		D3DGlobal.lastError = E_INVALID_OPERATION;
		return;
	}
	if (list == 0 || list >= (GLuint)m_maxLists) {
		logPrintf("WARNING: glNewList: invalid list id %u\n", list);
		D3DGlobal.lastError = E_INVALIDARG;
		return;
	}

	// Clear any existing list
	if (m_lists[list].entries) {
		UTIL_Free(m_lists[list].entries);
		m_lists[list].entries = nullptr;
	}
	m_lists[list].count = 0;
	m_lists[list].capacity = 0;
	m_lists[list].valid = true;

	m_currentList = list;
	m_recordMode = mode;
	m_recording = true;
}

void D3DListManager::EndList()
{
	if (!m_recording) {
		logPrintf("WARNING: glEndList called without glNewList\n");
		D3DGlobal.lastError = E_INVALID_OPERATION;
		return;
	}
	m_recording = false;
}

void D3DListManager::EnsureCapacity( D3DDisplayList *list )
{
	if (list->count < list->capacity) return;
	list->capacity = list->capacity ? list->capacity * 2 : 64;
	list->entries = (D3DListEntry*)UTIL_Realloc(list->entries, list->capacity * sizeof(D3DListEntry));
}

void D3DListManager::AddCommand( const D3DListEntry &entry )
{
	if (!m_recording) return;
	if (m_currentList == 0 || m_currentList >= (GLuint)m_maxLists) return;

	D3DDisplayList *list = &m_lists[m_currentList];
	EnsureCapacity(list);
	list->entries[list->count++] = entry;
}

void D3DListManager::CallList( GLuint list )
{
	if (m_recording) {
		// Record the call list command
		D3DListEntry entry;
		entry.cmd = DL_CMD_CALL_LIST;
		entry.ui[0] = list;
		AddCommand(entry);
		if (m_recordMode != GL_COMPILE_AND_EXECUTE)
			return;
	}

	if (list == 0 || list >= (GLuint)m_maxLists) return;
	if (!m_lists[list].valid) return;

	ExecuteList(&m_lists[list]);
}

void D3DListManager::CallLists( GLsizei n, GLenum type, const GLvoid *lists )
{
	if (!lists || n <= 0) return;

	for (GLsizei i = 0; i < n; ++i) {
		GLuint offset = 0;
		switch (type) {
		case GL_BYTE: offset = (GLuint)((const GLbyte*)lists)[i]; break;
		case GL_UNSIGNED_BYTE: offset = ((const GLubyte*)lists)[i]; break;
		case GL_SHORT: offset = (GLuint)((const GLshort*)lists)[i]; break;
		case GL_UNSIGNED_SHORT: offset = ((const GLushort*)lists)[i]; break;
		case GL_INT: offset = (GLuint)((const GLint*)lists)[i]; break;
		case GL_UNSIGNED_INT: offset = ((const GLuint*)lists)[i]; break;
		case GL_FLOAT: offset = (GLuint)((const GLfloat*)lists)[i]; break;
		default:
			logPrintf("WARNING: glCallLists: unsupported type 0x%x\n", type);
			return;
		}
		CallList(m_listBase + offset);
	}
}

void D3DListManager::ExecuteList( const D3DDisplayList *list )
{
	if (!list || !list->entries) return;

	++m_executing;

	for (int i = 0; i < list->count; ++i) {
		const D3DListEntry &e = list->entries[i];
		switch (e.cmd) {
		case DL_CMD_BEGIN:
			glBegin(e.e[0]);
			break;
		case DL_CMD_END:
			glEnd();
			break;
		case DL_CMD_VERTEX2F:
			glVertex2f(e.f[0], e.f[1]);
			break;
		case DL_CMD_VERTEX3F:
			glVertex3f(e.f[0], e.f[1], e.f[2]);
			break;
		case DL_CMD_VERTEX4F:
			glVertex4f(e.f[0], e.f[1], e.f[2], e.f[3]);
			break;
		case DL_CMD_NORMAL3F:
			glNormal3f(e.f[0], e.f[1], e.f[2]);
			break;
		case DL_CMD_COLOR4F:
			glColor4f(e.f[0], e.f[1], e.f[2], e.f[3]);
			break;
		case DL_CMD_TEXCOORD4F:
			glTexCoord4f(e.f[0], e.f[1], e.f[2], e.f[3]);
			break;
		case DL_CMD_MULTITEXCOORD4F:
			glMultiTexCoord4f(e.e[0], e.f[1], e.f[2], e.f[3], e.f[4]);
			break;
		case DL_CMD_ENABLE:
			glEnable(e.e[0]);
			break;
		case DL_CMD_DISABLE:
			glDisable(e.e[0]);
			break;
		case DL_CMD_BIND_TEXTURE:
			glBindTexture(e.bind.target, e.bind.id);
			break;
		case DL_CMD_TEX_ENVI:
			glTexEnvi(e.e[0], e.e[1], e.i[2]);
			break;
		case DL_CMD_TEX_ENVF:
			glTexEnvf(e.e[0], e.e[1], e.f[2]);
			break;
		case DL_CMD_TEX_PARAMETERI:
			glTexParameteri(e.e[0], e.e[1], e.i[2]);
			break;
		case DL_CMD_TEX_PARAMETERF:
			glTexParameterf(e.e[0], e.e[1], e.f[2]);
			break;
		case DL_CMD_MATRIX_MODE:
			glMatrixMode(e.e[0]);
			break;
		case DL_CMD_LOAD_IDENTITY:
			glLoadIdentity();
			break;
		case DL_CMD_LOAD_MATRIXF:
			glLoadMatrixf(e.f);
			break;
		case DL_CMD_MULT_MATRIXF:
			glMultMatrixf(e.f);
			break;
		case DL_CMD_PUSH_MATRIX:
			glPushMatrix();
			break;
		case DL_CMD_POP_MATRIX:
			glPopMatrix();
			break;
		case DL_CMD_TRANSLATEF:
			glTranslatef(e.f[0], e.f[1], e.f[2]);
			break;
		case DL_CMD_ROTATEF:
			glRotatef(e.f[0], e.f[1], e.f[2], e.f[3]);
			break;
		case DL_CMD_SCALEF:
			glScalef(e.f[0], e.f[1], e.f[2]);
			break;
		case DL_CMD_ORTHO:
			glOrtho(e.f[0], e.f[1], e.f[2], e.f[3], e.f[4], e.f[5]);
			break;
		case DL_CMD_FRUSTUM:
			glFrustum(e.f[0], e.f[1], e.f[2], e.f[3], e.f[4], e.f[5]);
			break;
		case DL_CMD_CLEAR:
			glClear(e.bits);
			break;
		case DL_CMD_CLEAR_COLOR:
			glClearColor(e.f[0], e.f[1], e.f[2], e.f[3]);
			break;
		case DL_CMD_CLEAR_DEPTH:
			glClearDepth(e.f[0]);
			break;
		case DL_CMD_DEPTH_FUNC:
			glDepthFunc(e.e[0]);
			break;
		case DL_CMD_DEPTH_MASK:
			glDepthMask((GLboolean)e.i[0]);
			break;
		case DL_CMD_BLEND_FUNC:
			glBlendFunc(e.e[0], e.e[1]);
			break;
		case DL_CMD_ALPHA_FUNC:
			glAlphaFunc(e.e[0], e.f[1]);
			break;
		case DL_CMD_SHADE_MODEL:
			glShadeModel(e.e[0]);
			break;
		case DL_CMD_CULL_FACE:
			glCullFace(e.e[0]);
			break;
		case DL_CMD_FRONT_FACE:
			glFrontFace(e.e[0]);
			break;
		case DL_CMD_POLYGON_MODE:
			glPolygonMode(e.e[0], e.e[1]);
			break;
		case DL_CMD_POLYGON_OFFSET:
			glPolygonOffset(e.f[0], e.f[1]);
			break;
		case DL_CMD_LIGHTFV:
			glLightfv(e.e[0], e.e[1], &e.f[2]);
			break;
		case DL_CMD_LIGHTF:
			glLightf(e.e[0], e.e[1], e.f[2]);
			break;
		case DL_CMD_LIGHT_MODELFV:
			glLightModelfv(e.e[0], &e.f[1]);
			break;
		case DL_CMD_LIGHT_MODELF:
			glLightModelf(e.e[0], e.f[1]);
			break;
		case DL_CMD_MATERIALFV:
			glMaterialfv(e.e[0], e.e[1], &e.f[2]);
			break;
		case DL_CMD_MATERIALF:
			glMaterialf(e.e[0], e.e[1], e.f[2]);
			break;
		case DL_CMD_COLOR_MATERIAL:
			glColorMaterial(e.e[0], e.e[1]);
			break;
		case DL_CMD_VIEWPORT:
			glViewport(e.i[0], e.i[1], e.i[2], e.i[3]);
			break;
		case DL_CMD_SCISSOR:
			glScissor(e.i[0], e.i[1], e.i[2], e.i[3]);
			break;
		case DL_CMD_LINE_WIDTH:
			glLineWidth(e.f[0]);
			break;
		case DL_CMD_POINT_SIZE:
			glPointSize(e.f[0]);
			break;
		case DL_CMD_STENCIL_FUNC:
			glStencilFunc(e.e[0], e.i[1], e.ui[2]);
			break;
		case DL_CMD_STENCIL_OP:
			glStencilOp(e.e[0], e.e[1], e.e[2]);
			break;
		case DL_CMD_STENCIL_MASK:
			glStencilMask(e.ui[0]);
			break;
		case DL_CMD_COLOR_MASK:
			glColorMask((GLboolean)e.i[0], (GLboolean)e.i[1], (GLboolean)e.i[2], (GLboolean)e.i[3]);
			break;
		case DL_CMD_FOGF:
			glFogf(e.e[0], e.f[1]);
			break;
		case DL_CMD_FOGFV:
			glFogfv(e.e[0], &e.f[1]);
			break;
		case DL_CMD_FOGI:
			glFogi(e.e[0], e.i[1]);
			break;
		case DL_CMD_CLIP_PLANE:
			{
				GLdouble eq[4] = { e.f[1], e.f[2], e.f[3], e.f[4] };
				glClipPlane(e.e[0], eq);
			}
			break;
		case DL_CMD_TEX_GENI:
			glTexGeni(e.e[0], e.e[1], e.i[2]);
			break;
		case DL_CMD_TEX_GENFV:
			glTexGenfv(e.e[0], e.e[1], &e.f[2]);
			break;
		case DL_CMD_PUSH_ATTRIB:
			glPushAttrib(e.bits);
			break;
		case DL_CMD_POP_ATTRIB:
			glPopAttrib();
			break;
		case DL_CMD_SECONDARY_COLOR3F:
			glSecondaryColor3f(e.f[0], e.f[1], e.f[2]);
			break;
		case DL_CMD_ACTIVE_TEXTURE:
			glActiveTexture(e.e[0]);
			break;
		case DL_CMD_CALL_LIST:
			CallList(e.ui[0]);
			break;
		case DL_CMD_DEPTH_RANGE:
			glDepthRange(e.f[0], e.f[1]);
			break;
		case DL_CMD_RECTF:
			glRectf(e.f[0], e.f[1], e.f[2], e.f[3]);
			break;
		default:
			break;
		}
	}

	--m_executing;
}

//==================================================================================
// GL API
//==================================================================================

OPENGL_API void WINAPI glListBase( GLuint base )
{
	if (!g_pListManager) return;
	g_pListManager->SetListBase(base);
}

OPENGL_API void WINAPI glNewList( GLuint list, GLenum mode )
{
	if (!g_pListManager) return;
	g_pListManager->NewList(list, mode);
}

OPENGL_API void WINAPI glEndList()
{
	if (!g_pListManager) return;
	g_pListManager->EndList();
}

OPENGL_API void WINAPI glCallList( GLuint list )
{
	if (!g_pListManager) return;
	g_pListManager->CallList(list);
}

OPENGL_API void WINAPI glCallLists( GLsizei n, GLenum type, const GLvoid *lists )
{
	if (!g_pListManager) return;
	g_pListManager->CallLists(n, type, lists);
}

OPENGL_API void WINAPI glDeleteLists( GLuint list, GLsizei range )
{
	if (!g_pListManager) return;
	g_pListManager->DeleteLists(list, range);
}

OPENGL_API GLuint WINAPI glGenLists( GLsizei range )
{
	if (!g_pListManager) return 0;
	return g_pListManager->GenLists(range);
}

OPENGL_API GLboolean WINAPI glIsList( GLuint list )
{
	if (!g_pListManager) return GL_FALSE;
	return g_pListManager->IsList(list);
}
