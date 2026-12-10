/***************************************************************************
* Copyright (C) 2011-2016, Crystice Softworks.
* 
* This file is part of QindieGL source code.
* Please note that QindieGL is not driver, it's emulator.
* 
* QindieGL source code is free software; you can redistribute it and/or 
* modify it under the terms of the GNU General Public License as 
* published by the Free Software Foundation; either version 2 of 
* the License, or (at your option) any later version.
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
#include "d3d_extension.hpp"

//This will enable export of our custom extensions
#define ALLOW_CHS_EXTENSIONS

//TODO:
//GL_ARB_depth_texture
//GL_ARB_vertex_buffer_object
//GL_ARB_point_sprite

//=========================================
// WGL_ARB_pixel_format constants
//=========================================
#define WGL_NUMBER_PIXEL_FORMATS_ARB    0x2000
#define WGL_DRAW_TO_WINDOW_ARB          0x2001
#define WGL_DRAW_TO_BITMAP_ARB          0x2002
#define WGL_ACCELERATION_ARB            0x2003
#define WGL_NEED_PALETTE_ARB            0x2004
#define WGL_NEED_SYSTEM_PALETTE_ARB     0x2005
#define WGL_SWAP_LAYER_BUFFERS_ARB      0x2006
#define WGL_SWAP_METHOD_ARB             0x2007
#define WGL_NUMBER_OVERLAYS_ARB         0x2008
#define WGL_NUMBER_UNDERLAYS_ARB        0x2009
#define WGL_TRANSPARENT_ARB             0x200A
#define WGL_SUPPORT_GDI_ARB             0x200F
#define WGL_SUPPORT_OPENGL_ARB          0x2010
#define WGL_DOUBLE_BUFFER_ARB           0x2011
#define WGL_STEREO_ARB                  0x2012
#define WGL_PIXEL_TYPE_ARB              0x2013
#define WGL_COLOR_BITS_ARB              0x2014
#define WGL_RED_BITS_ARB                0x2015
#define WGL_RED_SHIFT_ARB               0x2016
#define WGL_GREEN_BITS_ARB              0x2017
#define WGL_GREEN_SHIFT_ARB             0x2018
#define WGL_BLUE_BITS_ARB               0x2019
#define WGL_BLUE_SHIFT_ARB              0x201A
#define WGL_ALPHA_BITS_ARB              0x201B
#define WGL_ALPHA_SHIFT_ARB             0x201C
#define WGL_ACCUM_BITS_ARB              0x201D
#define WGL_ACCUM_RED_BITS_ARB          0x201E
#define WGL_ACCUM_GREEN_BITS_ARB        0x201F
#define WGL_ACCUM_BLUE_BITS_ARB         0x2020
#define WGL_ACCUM_ALPHA_BITS_ARB        0x2021
#define WGL_DEPTH_BITS_ARB              0x2022
#define WGL_STENCIL_BITS_ARB            0x2023
#define WGL_AUX_BUFFERS_ARB             0x2024
#define WGL_NO_ACCELERATION_ARB         0x2025
#define WGL_GENERIC_ACCELERATION_ARB    0x2026
#define WGL_FULL_ACCELERATION_ARB       0x2027
#define WGL_SWAP_EXCHANGE_ARB           0x2028
#define WGL_SWAP_COPY_ARB               0x2029
#define WGL_SWAP_UNDEFINED_ARB          0x202A
#define WGL_TYPE_RGBA_ARB               0x202B
#define WGL_TYPE_COLORINDEX_ARB         0x202C
#define WGL_SAMPLE_BUFFERS_ARB          0x2041
#define WGL_SAMPLES_ARB                 0x2042

OPENGL_API const char* WINAPI wglGetExtensionsStringARB( HDC )
{
	return D3DGlobal.szWExtensions;
}

//=========================================
// WGL_ARB_pixel_format implementation
//-----------------------------------------
// We only support a single pixel format (1)
// with RGBA 8/8/8/8, 24-bit depth, 8-bit stencil
//=========================================
static int WGL_GetPixelFormatAttribValue( int iPixelFormat, int iAttribute )
{
	// We only have pixel format 1
	if (iPixelFormat != 0 && iPixelFormat != 1) return 0;

	switch (iAttribute) {
	case WGL_NUMBER_PIXEL_FORMATS_ARB:  return 1;
	case WGL_DRAW_TO_WINDOW_ARB:        return GL_TRUE;
	case WGL_DRAW_TO_BITMAP_ARB:        return GL_FALSE;
	case WGL_ACCELERATION_ARB:          return WGL_FULL_ACCELERATION_ARB;
	case WGL_NEED_PALETTE_ARB:          return GL_FALSE;
	case WGL_NEED_SYSTEM_PALETTE_ARB:   return GL_FALSE;
	case WGL_SWAP_LAYER_BUFFERS_ARB:    return GL_FALSE;
	case WGL_SWAP_METHOD_ARB:           return WGL_SWAP_EXCHANGE_ARB;
	case WGL_NUMBER_OVERLAYS_ARB:       return 0;
	case WGL_NUMBER_UNDERLAYS_ARB:      return 0;
	case WGL_TRANSPARENT_ARB:           return GL_FALSE;
	case WGL_SUPPORT_GDI_ARB:           return GL_FALSE;
	case WGL_SUPPORT_OPENGL_ARB:        return GL_TRUE;
	case WGL_DOUBLE_BUFFER_ARB:         return GL_TRUE;
	case WGL_STEREO_ARB:                return GL_FALSE;
	case WGL_PIXEL_TYPE_ARB:            return WGL_TYPE_RGBA_ARB;
	case WGL_COLOR_BITS_ARB:            return 32;
	case WGL_RED_BITS_ARB:              return 8;
	case WGL_RED_SHIFT_ARB:             return 0;
	case WGL_GREEN_BITS_ARB:            return 8;
	case WGL_GREEN_SHIFT_ARB:           return 8;
	case WGL_BLUE_BITS_ARB:             return 8;
	case WGL_BLUE_SHIFT_ARB:            return 16;
	case WGL_ALPHA_BITS_ARB:            return 8;
	case WGL_ALPHA_SHIFT_ARB:           return 24;
	case WGL_ACCUM_BITS_ARB:            return 0;
	case WGL_ACCUM_RED_BITS_ARB:        return 0;
	case WGL_ACCUM_GREEN_BITS_ARB:      return 0;
	case WGL_ACCUM_BLUE_BITS_ARB:       return 0;
	case WGL_ACCUM_ALPHA_BITS_ARB:      return 0;
	case WGL_DEPTH_BITS_ARB:            return 24;
	case WGL_STENCIL_BITS_ARB:          return 8;
	case WGL_AUX_BUFFERS_ARB:           return 0;
	case WGL_SAMPLE_BUFFERS_ARB:        return 0;
	case WGL_SAMPLES_ARB:               return 0;
	default:
		logPrintf("WARNING: wglGetPixelFormatAttrib: unknown attribute 0x%x\n", iAttribute);
		return 0;
	}
}

OPENGL_API BOOL WINAPI wglGetPixelFormatAttribivARB( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, int *piValues )
{
	logPrintf("wglGetPixelFormatAttribivARB(format=%d, nAttribs=%u)\n", iPixelFormat, nAttributes);
	if (!piAttributes || !piValues) return FALSE;
	for (UINT i = 0; i < nAttributes; ++i) {
		piValues[i] = WGL_GetPixelFormatAttribValue( iPixelFormat, piAttributes[i] );
	}
	return TRUE;
}

OPENGL_API BOOL WINAPI wglGetPixelFormatAttribfvARB( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, FLOAT *pfValues )
{
	logPrintf("wglGetPixelFormatAttribfvARB(format=%d, nAttribs=%u)\n", iPixelFormat, nAttributes);
	if (!piAttributes || !pfValues) return FALSE;
	for (UINT i = 0; i < nAttributes; ++i) {
		pfValues[i] = (FLOAT)WGL_GetPixelFormatAttribValue( iPixelFormat, piAttributes[i] );
	}
	return TRUE;
}

OPENGL_API BOOL WINAPI wglChoosePixelFormatARB( HDC hdc, const int *piAttribIList, const FLOAT *pfAttribFList, UINT nMaxFormats, int *piFormats, UINT *nNumFormats )
{
	logPrintf("wglChoosePixelFormatARB(nMaxFormats=%u)\n", nMaxFormats);

	// Log requested attributes for debugging
	if (piAttribIList) {
		for (int i = 0; piAttribIList[i] != 0; i += 2) {
			logPrintf("  attrib 0x%x = %d\n", piAttribIList[i], piAttribIList[i+1]);
		}
	}

	// We only have one pixel format, always return it
	if (piFormats && nMaxFormats >= 1) {
		piFormats[0] = 1;
	}
	if (nNumFormats) {
		*nNumFormats = 1;
	}
	return TRUE;
}

typedef struct glext_entry_point_s
{
	char *name;
	char *extname;
	int  enabled;
	PROC func;
} glext_entry_point_t;

#define GL_EXT_ENTRY_POINT( postfix, extname, func, defaultEnable )		{ #func, "GL_" ## postfix ## "_" ## extname, defaultEnable, (PROC)func }, \
																		{ #func ## postfix, "GL_" ## postfix ## "_" ## extname, defaultEnable, (PROC)func }
#define WGL_EXT_ENTRY_POINT( postfix, extname, func, defaultEnable )	{ #func, "WGL_" ## postfix ## "_" ## extname, defaultEnable, (PROC)func }, \
																		{ #func ## postfix, "WGL_" ## postfix ## "_" ## extname, defaultEnable, (PROC)func }

//=========================================
// Stub implementations for GL functions
// that KOTOR2 queries via wglGetProcAddress
// and calls without NULL-checking.
//=========================================

// ARB_fragment_program / ARB_vertex_program stubs
static GLuint s_stubNextProgramId = 1;
static GLuint s_boundVertexProgram = 0;
static GLuint s_boundFragmentProgram = 0;

// Uploaded program text per program name, for logging and the F9 dump
#include <map>
#include <string>
#include <vector>
static std::map<GLuint, std::string> s_programText;

//-----------------------------------------------------------------------------
// Fragment program output alpha (see ARBFragmentAlpha). The alpha of
// result.color is traced back through MOV / MUL / TEX to texture units,
// fragment.color.primary, program.env components and literals.
//-----------------------------------------------------------------------------
static std::map<GLuint, ARBFragmentAlpha> s_fpAlpha;	// only programs whose alpha was understood
static const ARBFragmentAlpha *s_boundFPAlpha = nullptr;

const ARBFragmentAlpha* ARB_GetFragmentAlpha()
{
	return s_boundFPAlpha;
}

namespace {

struct FPStatement
{
	std::string					op;		// without _SAT
	std::string					dst;
	std::string					dstMask;
	std::vector<std::string>	src;
};

struct FPParam
{
	int		env;		// program.env index, -1 for a literal
	float	value[4];
};

struct FPExpr
{
	bool			ok;
	ARBFragmentAlpha	a;
};

std::string FP_Trim( const std::string &s )
{
	size_t b = 0, e = s.size();
	while (b < e && isspace( (unsigned char)s[b] )) ++b;
	while (e > b && isspace( (unsigned char)s[e - 1] )) --e;
	return s.substr( b, e - b );
}

int FP_Comp( char c )
{
	switch (c) {
	case 'x': case 'r': return 0;
	case 'y': case 'g': return 1;
	case 'z': case 'b': return 2;
	case 'w': case 'a': return 3;
	}
	return -1;
}

bool FP_IsSwizzle( const std::string &s )
{
	if (s.empty() || s.size() > 4)
		return false;
	for (char c : s)
		if (FP_Comp( c ) < 0)
			return false;
	return true;
}

// "name.swz" -> name, swz (only when the part after the last '.' is a swizzle)
void FP_SplitSwizzle( const std::string &operand, std::string &name, std::string &swz )
{
	const size_t dot = operand.rfind( '.' );
	if (dot != std::string::npos && FP_IsSwizzle( operand.substr( dot + 1 ) )) {
		name = operand.substr( 0, dot );
		swz = operand.substr( dot + 1 );
	} else {
		name = operand;
		swz.clear();
	}
}

// component of the source that lands in destination component 'comp'
int FP_SourceComp( const std::string &swz, int comp )
{
	if (swz.empty()) return comp;
	if (swz.size() == 1) return FP_Comp( swz[0] );
	if (swz.size() == 4) return FP_Comp( swz[comp] );
	return -1;
}

bool FP_ParseFloat( const std::string &s, float &v )
{
	if (s.empty() || !(isdigit( (unsigned char)s[0] ) || s[0] == '.'))
		return false;
	char *end = nullptr;
	v = (float)strtod( s.c_str(), &end );
	return end && *end == 0;
}

// "{ 1, 0.5, 0, 1 }" -> values (a single value is replicated)
bool FP_ParseLiteral( const std::string &s, float v[4] )
{
	std::string t = FP_Trim( s );
	if (t.size() < 2 || t.front() != '{' || t.back() != '}')
		return false;
	t = t.substr( 1, t.size() - 2 );
	int n = 0;
	size_t p = 0;
	while (p <= t.size() && n < 4) {
		size_t q = t.find( ',', p );
		if (q == std::string::npos) q = t.size();
		if (!FP_ParseFloat( FP_Trim( t.substr( p, q - p ) ), v[n] ))
			return false;
		++n;
		p = q + 1;
	}
	if (n == 0) return false;
	for (int i = n; i < 4; ++i) v[i] = (n == 1) ? v[0] : (i == 3 ? 1.0f : 0.0f);
	return true;
}

struct FPProgram
{
	std::vector<FPStatement>		code;
	std::map<std::string, FPParam>	params;
	std::map<std::string, bool>		attribs;	// true = fragment.color.primary
};

FPExpr FP_Fail() { FPExpr e; e.ok = false; return e; }

FPExpr FP_One()
{
	FPExpr e;
	e.ok = true;
	e.a.texUnit = -1;
	e.a.diffuse = false;
	e.a.imm = 1.0f;
	e.a.numEnv = 0;
	return e;
}

FPExpr FP_Mul( FPExpr a, const FPExpr &b )
{
	if (!a.ok || !b.ok)
		return FP_Fail();
	if (a.a.texUnit >= 0 && b.a.texUnit >= 0)
		return FP_Fail();
	if (a.a.diffuse && b.a.diffuse)
		return FP_Fail();
	if (b.a.texUnit >= 0) a.a.texUnit = b.a.texUnit;
	a.a.diffuse |= b.a.diffuse;
	a.a.imm *= b.a.imm;
	for (int i = 0; i < b.a.numEnv; ++i) {
		if (a.a.numEnv >= 2)
			return FP_Fail();
		a.a.env[a.a.numEnv] = b.a.env[i];
		a.a.envComp[a.a.numEnv] = b.a.envComp[i];
		++a.a.numEnv;
	}
	return a;
}

FPExpr FP_EvalStatement( const FPProgram &prog, int index, int comp, int depth );

FPExpr FP_EvalOperand( const FPProgram &prog, int before, const std::string &operandIn, int comp, int depth )
{
	const std::string operand = FP_Trim( operandIn );
	if (operand.empty() || operand[0] == '-' || depth > 16 || comp < 0)
		return FP_Fail();

	float v;
	if (FP_ParseFloat( operand, v )) {
		FPExpr e = FP_One();
		e.a.imm = v;
		return e;
	}
	float lit[4];
	if (FP_ParseLiteral( operand, lit )) {
		FPExpr e = FP_One();
		e.a.imm = lit[comp];
		return e;
	}

	std::string name, swz;
	FP_SplitSwizzle( operand, name, swz );
	const int c = FP_SourceComp( swz, comp );
	if (c < 0)
		return FP_Fail();

	auto envFactor = [&]( int env ) -> FPExpr {
		if (env < 0 || env >= MAX_VP_ENV_PARAMS)
			return FP_Fail();
		FPExpr e = FP_One();
		e.a.numEnv = 1;
		e.a.env[0] = env;
		e.a.envComp[0] = c;
		return e;
	};

	if (name.compare( 0, 12, "program.env[" ) == 0)
		return envFactor( atoi( name.c_str() + 12 ) );
	if (name == "fragment.color" || name == "fragment.color.primary") {
		if (c != 3) return FP_Fail();
		FPExpr e = FP_One();
		e.a.diffuse = true;
		return e;
	}
	auto p = prog.params.find( name );
	if (p != prog.params.end()) {
		if (p->second.env >= 0)
			return envFactor( p->second.env );
		FPExpr e = FP_One();
		e.a.imm = p->second.value[c];
		return e;
	}
	auto a = prog.attribs.find( name );
	if (a != prog.attribs.end()) {
		if (!a->second || c != 3) return FP_Fail();
		FPExpr e = FP_One();
		e.a.diffuse = true;
		return e;
	}

	// temporary: the last earlier write that covers component c
	const char compChars[4][2] = { { 'x', 'r' }, { 'y', 'g' }, { 'z', 'b' }, { 'w', 'a' } };
	for (int j = before - 1; j >= 0; --j) {
		const FPStatement &st = prog.code[j];
		if (st.dst != name)
			continue;
		if (!st.dstMask.empty() &&
			st.dstMask.find( compChars[c][0] ) == std::string::npos &&
			st.dstMask.find( compChars[c][1] ) == std::string::npos)
			continue;
		return FP_EvalStatement( prog, j, c, depth + 1 );
	}
	return FP_Fail();
}

FPExpr FP_EvalStatement( const FPProgram &prog, int index, int comp, int depth )
{
	const FPStatement &st = prog.code[index];
	if (st.op == "TEX" || st.op == "TXP" || st.op == "TXB") {
		if (comp != 3 || st.src.size() < 2)
			return FP_Fail();
		const std::string unit = FP_Trim( st.src[1] );
		if (unit.compare( 0, 8, "texture[" ) != 0)
			return FP_Fail();
		FPExpr e = FP_One();
		e.a.texUnit = atoi( unit.c_str() + 8 );
		return e;
	}
	if (st.op == "MOV" && st.src.size() == 1)
		return FP_EvalOperand( prog, index, st.src[0], comp, depth );
	if (st.op == "MUL" && st.src.size() == 2)
		return FP_Mul( FP_EvalOperand( prog, index, st.src[0], comp, depth ),
					   FP_EvalOperand( prog, index, st.src[1], comp, depth ) );
	return FP_Fail();
}

// split at top-level commas (inline literals contain commas)
std::vector<std::string> FP_SplitArgs( const std::string &s )
{
	std::vector<std::string> out;
	int braces = 0;
	size_t start = 0;
	for (size_t i = 0; i <= s.size(); ++i) {
		if (i < s.size() && s[i] == '{') ++braces;
		if (i < s.size() && s[i] == '}') --braces;
		if (i == s.size() || (s[i] == ',' && braces == 0)) {
			out.push_back( FP_Trim( s.substr( start, i - start ) ) );
			start = i + 1;
		}
	}
	return out;
}

bool FP_AnalyzeAlpha( const std::string &textIn, ARBFragmentAlpha &out )
{
	// strip comments
	std::string text;
	text.reserve( textIn.size() );
	for (size_t i = 0; i < textIn.size(); ++i) {
		if (textIn[i] == '#') {
			while (i < textIn.size() && textIn[i] != '\n') ++i;
			continue;
		}
		text += textIn[i];
	}

	FPProgram prog;
	size_t p = 0;
	while (p < text.size()) {
		size_t q = text.find( ';', p );
		if (q == std::string::npos) q = text.size();
		std::string stmt = FP_Trim( text.substr( p, q - p ) );
		p = q + 1;
		if (stmt.compare( 0, 2, "!!" ) == 0) {
			const size_t nl = stmt.find( '\n' );
			stmt = (nl == std::string::npos) ? std::string() : FP_Trim( stmt.substr( nl + 1 ) );
		}
		if (stmt.empty() || stmt == "END")
			continue;

		size_t sp = 0;
		while (sp < stmt.size() && !isspace( (unsigned char)stmt[sp] )) ++sp;
		std::string op = stmt.substr( 0, sp );
		const std::string rest = FP_Trim( stmt.substr( sp ) );

		if (op == "PARAM" || op == "ATTRIB") {
			const size_t eq = rest.find( '=' );
			if (eq == std::string::npos)
				continue;
			std::string name = FP_Trim( rest.substr( 0, eq ) );
			std::string value = FP_Trim( rest.substr( eq + 1 ) );
			int count = 1;
			const size_t br = name.find( '[' );
			if (br != std::string::npos) {
				count = atoi( name.c_str() + br + 1 );
				name = FP_Trim( name.substr( 0, br ) );
			}
			if (op == "ATTRIB") {
				prog.attribs[name] = (value == "fragment.color" || value == "fragment.color.primary");
				continue;
			}
			// program.env[N], { program.env[A..B] }, { program.env[A] }, literal
			if (!value.empty() && value.front() == '{' && value.find( "program.env[" ) != std::string::npos)
				value = FP_Trim( value.substr( 1, value.size() - 2 ) );
			if (value.compare( 0, 12, "program.env[" ) == 0) {
				const int first = atoi( value.c_str() + 12 );
				for (int i = 0; i < count; ++i) {
					FPParam pr;
					pr.env = first + i;
					const std::string key = (br != std::string::npos) ? name + "[" + std::to_string( i ) + "]" : name;
					prog.params[key] = pr;
				}
			} else {
				FPParam pr;
				pr.env = -1;
				float v;
				if (FP_ParseLiteral( value, pr.value ))
					prog.params[name] = pr;
				else if (FP_ParseFloat( value, v )) {
					pr.value[0] = pr.value[1] = pr.value[2] = pr.value[3] = v;
					prog.params[name] = pr;
				}
			}
			continue;
		}
		if (op == "TEMP" || op == "ALIAS" || op == "OUTPUT" || op == "OPTION" || op == "ADDRESS")
			continue;

		if (op.size() > 4 && op.compare( op.size() - 4, 4, "_SAT" ) == 0)
			op.resize( op.size() - 4 );
		std::vector<std::string> args = FP_SplitArgs( rest );
		if (args.empty())
			continue;
		FPStatement st;
		st.op = op;
		if (args[0].compare( 0, 12, "result.color" ) == 0) {
			st.dst = "result.color";
			std::string m = args[0].substr( 12 );
			if (m.compare( 0, 8, ".primary" ) == 0) m = m.substr( 8 );
			st.dstMask = (!m.empty() && m[0] == '.') ? m.substr( 1 ) : std::string();
		} else {
			FP_SplitSwizzle( args[0], st.dst, st.dstMask );
		}
		st.src.assign( args.begin() + 1, args.end() );
		prog.code.push_back( st );
	}

	// the last write of result.color's alpha
	for (int j = (int)prog.code.size() - 1; j >= 0; --j) {
		const FPStatement &st = prog.code[j];
		if (st.dst != "result.color")
			continue;
		if (!st.dstMask.empty() && st.dstMask.find( 'a' ) == std::string::npos && st.dstMask.find( 'w' ) == std::string::npos)
			continue;
		const FPExpr e = FP_EvalStatement( prog, j, 3, 0 );
		if (!e.ok)
			return false;
		out = e.a;
		return true;
	}
	return false;
}

} // namespace

static void ARB_UpdateBoundFragmentAlpha()
{
	auto it = s_fpAlpha.find( s_boundFragmentProgram );
	s_boundFPAlpha = (it != s_fpAlpha.end()) ? &it->second : nullptr;
}

static void APIENTRY stub_glGenPrograms(GLsizei n, GLuint *programs) {
	if (programs) for (GLsizei i = 0; i < n; i++) programs[i] = s_stubNextProgramId++;
	logPrintf("glGenProgramsARB: n=%d, first=%u\n", n, programs ? programs[0] : 0);
}
static void APIENTRY stub_glDeletePrograms(GLsizei n, const GLuint *programs) { (void)n; (void)programs; }
static void APIENTRY stub_glBindProgram(GLenum target, GLuint program) {
	if (target == 0x8620) s_boundVertexProgram = program;  // GL_VERTEX_PROGRAM_ARB
	if (target == 0x8804) { s_boundFragmentProgram = program; ARB_UpdateBoundFragmentAlpha(); } // GL_FRAGMENT_PROGRAM_ARB
}
static void APIENTRY stub_glProgramString(GLenum target, GLenum format, GLsizei len, const GLvoid *string) {
	const char *targetName = (target == 0x8620) ? "VERTEX" : (target == 0x8804) ? "FRAGMENT" : "UNKNOWN";
	GLuint progId = (target == 0x8620) ? s_boundVertexProgram : s_boundFragmentProgram;
	logPrintf("glProgramStringARB: target=%s(0x%x) program=%u len=%d\n", targetName, target, progId, len);
	if (string && len > 0) {
		// Store program text
		s_programText[progId].assign((const char*)string, len);
		if (target == 0x8804) {
			ARBFragmentAlpha fa;
			if (FP_AnalyzeAlpha( s_programText[progId], fa )) {
				s_fpAlpha[progId] = fa;
				logPrintf("FP %u output alpha: texture unit %d, diffuse %d, x %g, env factors %d (env[%d].%d env[%d].%d)\n", progId,
					fa.texUnit, fa.diffuse ? 1 : 0, fa.imm, fa.numEnv, fa.numEnv > 0 ? fa.env[0] : -1, fa.numEnv > 0 ? fa.envComp[0] : -1,
					fa.numEnv > 1 ? fa.env[1] : -1, fa.numEnv > 1 ? fa.envComp[1] : -1);
			} else {
				s_fpAlpha.erase( progId );
				logPrintf("FP %u output alpha: not understood, using the texture env alpha\n", progId);
			}
			ARB_UpdateBoundFragmentAlpha();
		}
		// Log the full program text
		char *buf = (char*)malloc(len + 1);
		if (buf) {
			memcpy(buf, string, len);
			buf[len] = 0;
			logPrintf("--- PROGRAM %u START ---\n%s\n--- PROGRAM %u END ---\n", progId, buf, progId);
			free(buf);
		}
	}
}
// --- Vertex program env parameter storage ---
// KOTOR2 uses env params 0-95 for VP lighting configuration.
// The VP computes per-vertex lighting from these params.
// We store them here and use them to configure D3D9 FF lighting.
// MAX_VP_ENV_PARAMS defined in d3d_extension.hpp
static float s_vpEnvParams[MAX_VP_ENV_PARAMS][4];
static float s_fpEnvParams[MAX_VP_ENV_PARAMS][4];
static bool s_vpEnvParamsDirty = true;

float (*GetVPEnvParams())[4] { return s_vpEnvParams; }

// F9 dump: which fragment program the draw expects and its env parameters
void ARB_DumpProgramState()
{
	if (!D3DState.EnableState.fragmentProgramEnabled)
		return;
	std::string text;
	auto it = s_programText.find(s_boundFragmentProgram);
	if (it != s_programText.end()) {
		text = it->second;
		for (char &c : text) if (c == '\n' || c == '\r') c = '|';
		if (text.size() > 600) text.resize(600);
	}
	logPrintf("    FP %u: %s\n", s_boundFragmentProgram, text.c_str());
	for (int i = 0; i < 8; ++i)
		logPrintf("    fp.env[%d]=(%g %g %g %g)\n", i, s_fpEnvParams[i][0], s_fpEnvParams[i][1], s_fpEnvParams[i][2], s_fpEnvParams[i][3]);
}
float (*GetFPEnvParams())[4] { return s_fpEnvParams; }
bool IsVPEnvDirty() { return s_vpEnvParamsDirty; }
void ClearVPEnvDirty() { s_vpEnvParamsDirty = false; }
static int s_vpEnvSetCount = 0;
int GetVPEnvSetCount() { return s_vpEnvSetCount; }

static void APIENTRY stub_glProgramEnvParameter4f(GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
	if (index < MAX_VP_ENV_PARAMS) {
		float *dst = (target == 0x8620) ? s_vpEnvParams[index] : s_fpEnvParams[index];
		dst[0] = x; dst[1] = y; dst[2] = z; dst[3] = w;
		if (target == 0x8620) { s_vpEnvParamsDirty = true; s_vpEnvSetCount++; }
	}
}
static void APIENTRY stub_glProgramEnvParameter4fv(GLenum target, GLuint index, const GLfloat *params) {
	if (index < MAX_VP_ENV_PARAMS && params) {
		float *dst = (target == 0x8620) ? s_vpEnvParams[index] : s_fpEnvParams[index];
		dst[0] = params[0]; dst[1] = params[1]; dst[2] = params[2]; dst[3] = params[3];
		if (target == 0x8620) { s_vpEnvParamsDirty = true; s_vpEnvSetCount++; }
	}
}
static void APIENTRY stub_glProgramEnvParameter4d(GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w) {
	if (index < MAX_VP_ENV_PARAMS) {
		float *dst = (target == 0x8620) ? s_vpEnvParams[index] : s_fpEnvParams[index];
		dst[0] = (float)x; dst[1] = (float)y; dst[2] = (float)z; dst[3] = (float)w;
		if (target == 0x8620) s_vpEnvParamsDirty = true;
	}
}
static void APIENTRY stub_glProgramEnvParameter4dv(GLenum target, GLuint index, const GLdouble *params) {
	if (index < MAX_VP_ENV_PARAMS && params) {
		float *dst = (target == 0x8620) ? s_vpEnvParams[index] : s_fpEnvParams[index];
		dst[0] = (float)params[0]; dst[1] = (float)params[1]; dst[2] = (float)params[2]; dst[3] = (float)params[3];
		if (target == 0x8620) s_vpEnvParamsDirty = true;
	}
}
static void APIENTRY stub_glProgramLocalParameter4f(GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
	(void)target; (void)index; (void)x; (void)y; (void)z; (void)w;
}
static void APIENTRY stub_glProgramLocalParameter4fv(GLenum target, GLuint index, const GLfloat *params) {
	(void)target; (void)index; (void)params;
}
static void APIENTRY stub_glProgramLocalParameter4d(GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w) {
	(void)target; (void)index; (void)x; (void)y; (void)z; (void)w;
}
static void APIENTRY stub_glProgramLocalParameter4dv(GLenum target, GLuint index, const GLdouble *params) {
	(void)target; (void)index; (void)params;
}
static void APIENTRY stub_glGetProgramEnvParameterfv(GLenum target, GLuint index, GLfloat *params) {
	(void)target; (void)index; if (params) { params[0]=params[1]=params[2]=params[3]=0.0f; }
}
static void APIENTRY stub_glGetProgramEnvParameterdv(GLenum target, GLuint index, GLdouble *params) {
	(void)target; (void)index; if (params) { params[0]=params[1]=params[2]=params[3]=0.0; }
}
static void APIENTRY stub_glGetProgramLocalParameterfv(GLenum target, GLuint index, GLfloat *params) {
	(void)target; (void)index; if (params) { params[0]=params[1]=params[2]=params[3]=0.0f; }
}
static void APIENTRY stub_glGetProgramLocalParameterdv(GLenum target, GLuint index, GLdouble *params) {
	(void)target; (void)index; if (params) { params[0]=params[1]=params[2]=params[3]=0.0; }
}
static void APIENTRY stub_glGetProgramiv(GLenum target, GLenum pname, GLint *params) {
	(void)target; (void)pname; if (params) *params = 0;
}
static void APIENTRY stub_glGetProgramString(GLenum target, GLenum pname, GLvoid *string) {
	(void)target; (void)pname; if (string) *(char*)string = 0;
}
static GLboolean APIENTRY stub_glIsProgram(GLuint program) { (void)program; return GL_FALSE; }

// GL_EXT_framebuffer_object / core FBO stubs
static GLuint s_stubNextFboId = 1;
static GLuint s_stubNextRboId = 1;

static void APIENTRY stub_glGenFramebuffers(GLsizei n, GLuint *framebuffers) {
	if (framebuffers) for (GLsizei i = 0; i < n; i++) framebuffers[i] = s_stubNextFboId++;
}
static void APIENTRY stub_glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers) { (void)n; (void)framebuffers; }
static void APIENTRY stub_glBindFramebuffer(GLenum target, GLuint framebuffer) { (void)target; (void)framebuffer; }
static void APIENTRY stub_glGenRenderbuffers(GLsizei n, GLuint *renderbuffers) {
	if (renderbuffers) for (GLsizei i = 0; i < n; i++) renderbuffers[i] = s_stubNextRboId++;
}
static void APIENTRY stub_glDeleteRenderbuffers(GLsizei n, const GLuint *renderbuffers) { (void)n; (void)renderbuffers; }
static void APIENTRY stub_glBindRenderbuffer(GLenum target, GLuint renderbuffer) { (void)target; (void)renderbuffer; }
static void APIENTRY stub_glRenderbufferStorage(GLenum target, GLenum internalformat, GLsizei width, GLsizei height) {
	(void)target; (void)internalformat; (void)width; (void)height;
}
static GLenum APIENTRY stub_glCheckFramebufferStatus(GLenum target) { (void)target; return 0x8CD5; /* GL_FRAMEBUFFER_COMPLETE */ }
static void APIENTRY stub_glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level) {
	(void)target; (void)attachment; (void)textarget; (void)texture; (void)level;
}
static void APIENTRY stub_glFramebufferRenderbuffer(GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer) {
	(void)target; (void)attachment; (void)renderbuffertarget; (void)renderbuffer;
}
static void APIENTRY stub_glGetFramebufferAttachmentParameteriv(GLenum target, GLenum attachment, GLenum pname, GLint *params) {
	(void)target; (void)attachment; (void)pname; if (params) *params = 0;
}
static void APIENTRY stub_glGetRenderbufferParameteriv(GLenum target, GLenum pname, GLint *params) {
	(void)target; (void)pname; if (params) *params = 0;
}
static void APIENTRY stub_glGenerateMipmap(GLenum target) { (void)target; }
static GLboolean APIENTRY stub_glIsFramebuffer(GLuint framebuffer) { (void)framebuffer; return GL_FALSE; }
static GLboolean APIENTRY stub_glIsRenderbuffer(GLuint renderbuffer) { (void)renderbuffer; return GL_FALSE; }

// ARB_vertex_buffer_object - real implementation
// We store VBO data in system memory. When a VBO is bound, gl*Pointer calls
// receive byte offsets instead of real pointers. We resolve these at draw time.
// Every write bumps the buffer's version and records the frame, so the draw
// cache in d3d_array.cpp can tell static buffers from ones rewritten per frame.
#include <vector>

extern int g_qglFrameCount;

struct GLBufferObject {
	GLubyte *data;
	GLsizei  size;
	GLenum   usage;
	unsigned version;
	int      lastWriteFrame;
	GLBufferObject() : data(NULL), size(0), usage(0), version(0), lastWriteFrame(0) {}
	~GLBufferObject() { if (data) free(data); }
	void Touch() { ++version; lastWriteFrame = g_qglFrameCount; }
};

// Buffer names come from stub_glGenBuffers and are never reused, so a vector
// indexed by name replaces the per-pointer std::map lookups.
static const GLuint c_MaxBufferName = (1u << 22);
static std::vector<GLBufferObject*> s_bufferObjects;
static GLuint s_stubNextBufferId = 1;
static GLuint s_boundArrayBuffer = 0;         // GL_ARRAY_BUFFER_ARB
static GLuint s_boundElementBuffer = 0;       // GL_ELEMENT_ARRAY_BUFFER_ARB

static inline GLBufferObject* VBO_Find(GLuint id) {
	return (id < s_bufferObjects.size()) ? s_bufferObjects[id] : NULL;
}

static inline GLuint VBO_TargetBinding(GLenum target) {
	return (target == 0x8892) ? s_boundArrayBuffer : (target == 0x8893) ? s_boundElementBuffer : 0;
}

static const GLubyte* VBO_Resolve(GLuint id, const GLvoid *offset, GLuint *outVbo) {
	GLBufferObject *bo = id ? VBO_Find(id) : NULL;
	if (!bo || !bo->data) {
		if (outVbo) *outVbo = 0;
		return (const GLubyte*)offset;
	}
	if (outVbo) *outVbo = id;
	return bo->data + (size_t)offset;
}

// Public accessors for d3d_array.cpp to resolve VBO offsets
const GLubyte* VBO_GetArrayBufferPointer(const GLvoid *offset) {
	return VBO_Resolve(s_boundArrayBuffer, offset, NULL);
}

const GLubyte* VBO_GetElementBufferPointer(const GLvoid *offset) {
	return VBO_Resolve(s_boundElementBuffer, offset, NULL);
}

const GLubyte* VBO_ResolveArrayPointer(const GLvoid *offset, GLuint *outVbo) {
	return VBO_Resolve(s_boundArrayBuffer, offset, outVbo);
}

const GLubyte* VBO_ResolveElementPointer(const GLvoid *offset, GLuint *outVbo) {
	return VBO_Resolve(s_boundElementBuffer, offset, outVbo);
}

bool VBO_GetVersion(GLuint id, unsigned *version, int *lastWriteFrame) {
	GLBufferObject *bo = VBO_Find(id);
	if (!bo || !bo->data) return false;
	*version = bo->version;
	*lastWriteFrame = bo->lastWriteFrame;
	return true;
}

GLuint VBO_GetBoundArrayBuffer() { return s_boundArrayBuffer; }
GLuint VBO_GetBoundElementBuffer() { return s_boundElementBuffer; }

static void APIENTRY stub_glGenBuffers(GLsizei n, GLuint *buffers) {
	if (buffers) for (GLsizei i = 0; i < n; i++) buffers[i] = s_stubNextBufferId++;
}
static void APIENTRY stub_glDeleteBuffers(GLsizei n, const GLuint *buffers) {
	if (!buffers) return;
	for (GLsizei i = 0; i < n; i++) {
		GLBufferObject *bo = VBO_Find(buffers[i]);
		if (bo) {
			delete bo;
			s_bufferObjects[buffers[i]] = NULL;
		}
		if (s_boundArrayBuffer == buffers[i]) s_boundArrayBuffer = 0;
		if (s_boundElementBuffer == buffers[i]) s_boundElementBuffer = 0;
	}
}
static void APIENTRY stub_glBindBuffer(GLenum target, GLuint buffer) {
	if (target == 0x8892) s_boundArrayBuffer = buffer;        // GL_ARRAY_BUFFER_ARB
	else if (target == 0x8893) s_boundElementBuffer = buffer;  // GL_ELEMENT_ARRAY_BUFFER_ARB
}
static void APIENTRY stub_glBufferData(GLenum target, GLsizei size, const GLvoid *data, GLenum usage) {
	GLuint id = VBO_TargetBinding(target);
	if (id == 0 || id >= c_MaxBufferName) return;
	if (id >= s_bufferObjects.size())
		s_bufferObjects.resize(id + 1024, NULL);
	GLBufferObject *bo = s_bufferObjects[id];
	if (!bo) {
		bo = new GLBufferObject();
		s_bufferObjects[id] = bo;
	}
	// KOTOR re-specifies its dirty buffers with glBufferData at the same size;
	// keep the allocation so the resolved pointers stay put.
	if (bo->data && bo->size != size) { free(bo->data); bo->data = NULL; }
	bo->size = size;
	bo->usage = usage;
	if (size > 0) {
		if (!bo->data)
			bo->data = (GLubyte*)malloc(size);
		if (bo->data && data) {
			memcpy(bo->data, data, size);
		} else if (bo->data) {
			memset(bo->data, 0, size);
		}
	}
	bo->Touch();
}
static void APIENTRY stub_glBufferSubData(GLenum target, GLint offset, GLsizei size, const GLvoid *data) {
	GLuint id = VBO_TargetBinding(target);
	if (id == 0 || !data) return;
	GLBufferObject *bo = VBO_Find(id);
	if (bo && bo->data) {
		if (offset + size <= bo->size) {
			memcpy(bo->data + offset, data, size);
			bo->Touch();
		}
	}
}
static void APIENTRY stub_glGetBufferSubData(GLenum target, GLint offset, GLsizei size, GLvoid *data) {
	GLuint id = VBO_TargetBinding(target);
	if (id == 0 || !data) return;
	GLBufferObject *bo = VBO_Find(id);
	if (bo && bo->data) {
		if (offset + size <= bo->size) {
			memcpy(data, bo->data + offset, size);
		}
	}
}
static GLvoid* APIENTRY stub_glMapBuffer(GLenum target, GLenum access) {
	GLuint id = VBO_TargetBinding(target);
	if (id == 0) return NULL;
	GLBufferObject *bo = VBO_Find(id);
	if (bo && bo->data) {
		if (access != 0x88B8 /* GL_READ_ONLY_ARB */)
			bo->Touch();
		return bo->data;
	}
	return NULL;
}
static GLboolean APIENTRY stub_glUnmapBuffer(GLenum target) {
	// the mapped pointer may have been written up to now; count it as a write
	GLBufferObject *bo = VBO_Find(VBO_TargetBinding(target));
	if (bo && bo->data) bo->Touch();
	return GL_TRUE;
}
static void APIENTRY stub_glGetBufferParameteriv(GLenum target, GLenum pname, GLint *params) {
	if (!params) return;
	GLuint id = VBO_TargetBinding(target);
	if (id == 0) { *params = 0; return; }
	GLBufferObject *bo = VBO_Find(id);
	if (!bo) { *params = 0; return; }
	switch (pname) {
	case 0x8764: *params = bo->size; break;  // GL_BUFFER_SIZE_ARB
	case 0x8765: *params = bo->usage; break;  // GL_BUFFER_USAGE_ARB
	case 0x88BC: *params = 0x88B8; break;              // GL_BUFFER_ACCESS_ARB -> GL_READ_WRITE_ARB
	case 0x88BD: *params = GL_FALSE; break;             // GL_BUFFER_MAPPED_ARB
	default: *params = 0; break;
	}
}
static void APIENTRY stub_glGetBufferPointerv(GLenum target, GLenum pname, GLvoid **params) {
	(void)pname;
	if (!params) return;
	GLuint id = VBO_TargetBinding(target);
	if (id == 0) { *params = NULL; return; }
	GLBufferObject *bo = VBO_Find(id);
	if (bo && bo->data) {
		*params = bo->data;
	} else {
		*params = NULL;
	}
}
static GLboolean APIENTRY stub_glIsBuffer(GLuint buffer) {
	return VBO_Find(buffer) ? GL_TRUE : GL_FALSE;
}

// Vertex attrib stubs (ARB_vertex_program)
static void APIENTRY stub_glVertexAttrib1f(GLuint index, GLfloat x) { (void)index; (void)x; }
static void APIENTRY stub_glVertexAttrib2f(GLuint index, GLfloat x, GLfloat y) { (void)index; (void)x; (void)y; }
static void APIENTRY stub_glVertexAttrib3f(GLuint index, GLfloat x, GLfloat y, GLfloat z) { (void)index; (void)x; (void)y; (void)z; }
static void APIENTRY stub_glVertexAttrib4f(GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w) { (void)index; (void)x; (void)y; (void)z; (void)w; }
static void APIENTRY stub_glVertexAttrib1fv(GLuint index, const GLfloat *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib2fv(GLuint index, const GLfloat *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib3fv(GLuint index, const GLfloat *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4fv(GLuint index, const GLfloat *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib1s(GLuint index, GLshort x) { (void)index; (void)x; }
static void APIENTRY stub_glVertexAttrib2s(GLuint index, GLshort x, GLshort y) { (void)index; (void)x; (void)y; }
static void APIENTRY stub_glVertexAttrib3s(GLuint index, GLshort x, GLshort y, GLshort z) { (void)index; (void)x; (void)y; (void)z; }
static void APIENTRY stub_glVertexAttrib4s(GLuint index, GLshort x, GLshort y, GLshort z, GLshort w) { (void)index; (void)x; (void)y; (void)z; (void)w; }
static void APIENTRY stub_glVertexAttrib1d(GLuint index, GLdouble x) { (void)index; (void)x; }
static void APIENTRY stub_glVertexAttrib2d(GLuint index, GLdouble x, GLdouble y) { (void)index; (void)x; (void)y; }
static void APIENTRY stub_glVertexAttrib3d(GLuint index, GLdouble x, GLdouble y, GLdouble z) { (void)index; (void)x; (void)y; (void)z; }
static void APIENTRY stub_glVertexAttrib4d(GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w) { (void)index; (void)x; (void)y; (void)z; (void)w; }
static void APIENTRY stub_glVertexAttrib4Nub(GLuint index, GLubyte x, GLubyte y, GLubyte z, GLubyte w) { (void)index; (void)x; (void)y; (void)z; (void)w; }
static void APIENTRY stub_glVertexAttrib1sv(GLuint index, const GLshort *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib1dv(GLuint index, const GLdouble *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib2sv(GLuint index, const GLshort *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib2dv(GLuint index, const GLdouble *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib3sv(GLuint index, const GLshort *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib3dv(GLuint index, const GLdouble *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4bv(GLuint index, const GLbyte *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4sv(GLuint index, const GLshort *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4iv(GLuint index, const GLint *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4ubv(GLuint index, const GLubyte *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4usv(GLuint index, const GLushort *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4uiv(GLuint index, const GLuint *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4dv(GLuint index, const GLdouble *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4Nbv(GLuint index, const GLbyte *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4Nsv(GLuint index, const GLshort *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4Niv(GLuint index, const GLint *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4Nubv(GLuint index, const GLubyte *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4Nusv(GLuint index, const GLushort *v) { (void)index; (void)v; }
static void APIENTRY stub_glVertexAttrib4Nuiv(GLuint index, const GLuint *v) { (void)index; (void)v; }
// Map generic vertex attrib indices to legacy vertex arrays (NVIDIA aliasing convention)
// Attrib 0 = position, 2 = normal, 3 = color, 4 = secondary color, 5 = fog coord
// Attribs 8..15 = texcoord TMU 0..7
static void APIENTRY stub_glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pointer) {
	(void)normalized;
	GLuint dataVbo = 0;
	const GLubyte *dataPtr = VBO_ResolveArrayPointer(pointer, &dataVbo);
	switch (index) {
	case 0: // position
		D3DState.ClientVertexArrayState.vertexInfo.elementCount = size;
		D3DState.ClientVertexArrayState.vertexInfo.elementType = type;
		D3DState.ClientVertexArrayState.vertexInfo.stride = stride;
		D3DState.ClientVertexArrayState.vertexInfo.data = dataPtr;
		D3DState.ClientVertexArrayState.vertexInfo.vbo = dataVbo;
		D3DState.ClientVertexArrayState.vertexInfo._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast = -1;
		break;
	case 1: // blend weights (bone weights for skinning)
		D3DState.ClientVertexArrayState.weightInfo.elementCount = size;
		D3DState.ClientVertexArrayState.weightInfo.elementType = type;
		D3DState.ClientVertexArrayState.weightInfo.stride = stride;
		D3DState.ClientVertexArrayState.weightInfo.data = dataPtr;
		D3DState.ClientVertexArrayState.weightInfo.vbo = dataVbo;
		D3DState.ClientVertexArrayState.weightInfo._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.weightInfo._internal.compiledLast = -1;
		break;
	case 2: // normal
		D3DState.ClientVertexArrayState.normalInfo.elementCount = 3;
		D3DState.ClientVertexArrayState.normalInfo.elementType = type;
		D3DState.ClientVertexArrayState.normalInfo.stride = stride;
		D3DState.ClientVertexArrayState.normalInfo.data = dataPtr;
		D3DState.ClientVertexArrayState.normalInfo.vbo = dataVbo;
		D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
		break;
	case 3: // primary color
		D3DState.ClientVertexArrayState.colorInfo.elementCount = size;
		D3DState.ClientVertexArrayState.colorInfo.elementType = type;
		D3DState.ClientVertexArrayState.colorInfo.stride = stride;
		D3DState.ClientVertexArrayState.colorInfo.data = dataPtr;
		D3DState.ClientVertexArrayState.colorInfo.vbo = dataVbo;
		D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
		break;
	case 4: // secondary color
		D3DState.ClientVertexArrayState.color2Info.elementCount = size;
		D3DState.ClientVertexArrayState.color2Info.elementType = type;
		D3DState.ClientVertexArrayState.color2Info.stride = stride;
		D3DState.ClientVertexArrayState.color2Info.data = dataPtr;
		D3DState.ClientVertexArrayState.color2Info.vbo = dataVbo;
		D3DState.ClientVertexArrayState.color2Info._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.color2Info._internal.compiledLast = -1;
		break;
	case 5: // fog coord
		D3DState.ClientVertexArrayState.fogInfo.elementCount = 1;
		D3DState.ClientVertexArrayState.fogInfo.elementType = type;
		D3DState.ClientVertexArrayState.fogInfo.stride = stride;
		D3DState.ClientVertexArrayState.fogInfo.data = dataPtr;
		D3DState.ClientVertexArrayState.fogInfo.vbo = dataVbo;
		break;
	default:
		if (index >= 8 && index < 8 + MAX_D3D_TMU) {
			int tmu = index - 8;
			D3DState.ClientVertexArrayState.texCoordInfo[tmu].elementCount = size;
			D3DState.ClientVertexArrayState.texCoordInfo[tmu].elementType = type;
			D3DState.ClientVertexArrayState.texCoordInfo[tmu].stride = stride;
			D3DState.ClientVertexArrayState.texCoordInfo[tmu].data = dataPtr;
			D3DState.ClientVertexArrayState.texCoordInfo[tmu].vbo = dataVbo;
			D3DState.ClientVertexArrayState.texCoordInfo[tmu]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[tmu]._internal.compiledLast = -1;
		}
		break;
	}
}
static void APIENTRY stub_glEnableVertexAttribArray(GLuint index) {
	switch (index) {
	case 0: D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_VERTEX_BIT; break;
	case 1: D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_WEIGHT_BIT; break;
	case 2: D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_NORMAL_BIT; break;
	case 3: D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_COLOR_BIT; break;
	case 4: D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_COLOR2_BIT; break;
	case 5: D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_FOG_BIT; break;
	default:
		if (index >= 8 && index < 8 + MAX_D3D_TMU) {
			DWORD bit = 1 << (VA_TEXTURE_BIT_SHIFT + (index - 8));
			D3DState.ClientVertexArrayState.vertexArrayEnable |= bit;
		}
		break;
	}
}
static void APIENTRY stub_glDisableVertexAttribArray(GLuint index) {
	switch (index) {
	case 0: D3DState.ClientVertexArrayState.vertexArrayEnable &= ~VA_ENABLE_VERTEX_BIT; break;
	case 1: D3DState.ClientVertexArrayState.vertexArrayEnable &= ~VA_ENABLE_WEIGHT_BIT; break;
	case 2: D3DState.ClientVertexArrayState.vertexArrayEnable &= ~VA_ENABLE_NORMAL_BIT; break;
	case 3: D3DState.ClientVertexArrayState.vertexArrayEnable &= ~VA_ENABLE_COLOR_BIT; break;
	case 4: D3DState.ClientVertexArrayState.vertexArrayEnable &= ~VA_ENABLE_COLOR2_BIT; break;
	case 5: D3DState.ClientVertexArrayState.vertexArrayEnable &= ~VA_ENABLE_FOG_BIT; break;
	default:
		if (index >= 8 && index < 8 + MAX_D3D_TMU) {
			DWORD bit = 1 << (VA_TEXTURE_BIT_SHIFT + (index - 8));
			D3DState.ClientVertexArrayState.vertexArrayEnable &= ~bit;
		}
		break;
	}
}
static void APIENTRY stub_glGetVertexAttribdv(GLuint index, GLenum pname, GLdouble *params) { (void)index; (void)pname; if (params) *params = 0; }
static void APIENTRY stub_glGetVertexAttribfv(GLuint index, GLenum pname, GLfloat *params) { (void)index; (void)pname; if (params) *params = 0; }
static void APIENTRY stub_glGetVertexAttribiv(GLuint index, GLenum pname, GLint *params) { (void)index; (void)pname; if (params) *params = 0; }
static void APIENTRY stub_glGetVertexAttribPointerv(GLuint index, GLenum pname, GLvoid **pointer) { (void)index; (void)pname; if (pointer) *pointer = NULL; }

static glext_entry_point_t glext_EntryPoints[] =
{
	//GL_EXT_texture_object (not and extension in GL 1.1)
	GL_EXT_ENTRY_POINT( "EXT", "texture_object", glDeleteTextures, -2 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture_object", glGenTextures, -2 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture_object", glIsTexture, -2 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture_object", glBindTexture, -2 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture_object", glAreTexturesResident, -2 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture_object", glPrioritizeTextures, -2 ),

	//GL_ARB_texture_compression
	GL_EXT_ENTRY_POINT( "ARB", "texture_compression", glCompressedTexImage1D, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "texture_compression", glCompressedTexImage2D, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "texture_compression", glCompressedTexImage3D, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "texture_compression", glCompressedTexSubImage1D, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "texture_compression", glCompressedTexSubImage2D, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "texture_compression", glCompressedTexSubImage3D, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "texture_compression", glGetCompressedTexImage, -1 ),

	//GL_ARB_multitexture
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glActiveTexture, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glClientActiveTexture, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1s, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1i, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1f, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1d, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2s, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2i, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2f, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2d, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3s, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3i, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3f, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3d, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4s, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4i, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4f, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4d, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1sv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1iv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1fv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord1dv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2sv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2iv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2fv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord2dv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3sv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3iv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3fv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord3dv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4sv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4iv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4fv, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "multitexture", glMultiTexCoord4dv, -1 ),

	//GL_ARB_transpose_matrix
	GL_EXT_ENTRY_POINT( "ARB", "transpose_matrix", glLoadTransposeMatrixf, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "transpose_matrix", glLoadTransposeMatrixd, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "transpose_matrix", glMultTransposeMatrixf, -1 ),
	GL_EXT_ENTRY_POINT( "ARB", "transpose_matrix", glMultTransposeMatrixd, -1 ),

	//GL_EXT_blend_color
	GL_EXT_ENTRY_POINT( "EXT", "blend_color", glBlendColor, -1 ),

	//GL_EXT_blend_minmax and GL_EXT_blend_subtract
	GL_EXT_ENTRY_POINT( "EXT", "blend_minmax", glBlendEquation, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "blend_subtract", glBlendEquation, -1 ),

	//GL_EXT_compiled_vertex_array
	GL_EXT_ENTRY_POINT( "EXT", "compiled_vertex_array", glLockArrays, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "compiled_vertex_array", glUnlockArrays, -1 ),

	//GL_EXT_draw_range_elements
	GL_EXT_ENTRY_POINT( "EXT", "draw_range_elements", glDrawRangeElements, -1 ),

	//GL_EXT_multi_draw_arrays
	GL_EXT_ENTRY_POINT( "EXT", "multi_draw_arrays", glMultiDrawArrays, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "multi_draw_arrays", glMultiDrawElements, -1 ),
	GL_EXT_ENTRY_POINT( "SUN", "multi_draw_arrays", glMultiDrawArrays, -1 ),
	GL_EXT_ENTRY_POINT( "SUN", "multi_draw_arrays", glMultiDrawElements, -1 ),

	//GL_EXT_secondary_color
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3b, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3bv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3d, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3dv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3f, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3fv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3i, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3iv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3s, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3sv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3ub, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3ubv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3ui, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3uiv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3us, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColor3usv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "secondary_color", glSecondaryColorPointer, -1 ),

	//GL_EXT_fog_coord
	GL_EXT_ENTRY_POINT( "EXT", "fog_coord", glFogCoordd, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "fog_coord", glFogCoordf, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "fog_coord", glFogCoorddv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "fog_coord", glFogCoordfv, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "fog_coord", glFogCoordPointer, -1 ),

	//GL_SGIS_multitexture
	GL_EXT_ENTRY_POINT( "SGIS", "multitexture", glSelectTexture, -1 ),
	GL_EXT_ENTRY_POINT( "SGIS", "multitexture", glMTexCoord2f, -1 ),
	GL_EXT_ENTRY_POINT( "SGIS", "multitexture", glMTexCoord2fv, -1 ),

	//GL_EXT_texture3D
	GL_EXT_ENTRY_POINT( "EXT", "texture3D", glTexImage3D, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture3D", glTexSubImage3D, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture3D", glCopyTexImage3D, -1 ),
	GL_EXT_ENTRY_POINT( "EXT", "texture3D", glCopyTexSubImage3D, -1 ),

	//GL_EXT_stencil_two_side
	GL_EXT_ENTRY_POINT( "EXT", "stencil_two_side", glActiveStencilFace, -1 ),

	//WGL_EXT_swap_control
	WGL_EXT_ENTRY_POINT( "EXT", "swap_control", wglSwapInterval, -2 ),
	WGL_EXT_ENTRY_POINT( "EXT", "swap_control", wglGetSwapInterval, -2 ),

	//WGL_ARB_extensions_string
	WGL_EXT_ENTRY_POINT( "ARB", "extensions_string", wglGetExtensionsStringARB, -2 ),

	//WGL_ARB_pixel_format
	WGL_EXT_ENTRY_POINT( "ARB", "pixel_format", wglGetPixelFormatAttribivARB, -2 ),
	WGL_EXT_ENTRY_POINT( "ARB", "pixel_format", wglGetPixelFormatAttribfvARB, -2 ),
	WGL_EXT_ENTRY_POINT( "ARB", "pixel_format", wglChoosePixelFormatARB, -2 ),

	//GL_ARB_fragment_program / GL_ARB_vertex_program stubs
	{ "glGenProgramsARB", "GL_ARB_fragment_program", 1, (PROC)stub_glGenPrograms },
	{ "glDeleteProgramsARB", "GL_ARB_fragment_program", 1, (PROC)stub_glDeletePrograms },
	{ "glBindProgramARB", "GL_ARB_fragment_program", 1, (PROC)stub_glBindProgram },
	{ "glProgramStringARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramString },
	{ "glProgramEnvParameter4fARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramEnvParameter4f },
	{ "glProgramEnvParameter4fvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramEnvParameter4fv },
	{ "glProgramEnvParameter4dARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramEnvParameter4d },
	{ "glProgramEnvParameter4dvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramEnvParameter4dv },
	{ "glProgramLocalParameter4fARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramLocalParameter4f },
	{ "glProgramLocalParameter4fvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramLocalParameter4fv },
	{ "glProgramLocalParameter4dARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramLocalParameter4d },
	{ "glProgramLocalParameter4dvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glProgramLocalParameter4dv },
	{ "glGetProgramEnvParameterfvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glGetProgramEnvParameterfv },
	{ "glGetProgramEnvParameterdvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glGetProgramEnvParameterdv },
	{ "glGetProgramLocalParameterfvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glGetProgramLocalParameterfv },
	{ "glGetProgramLocalParameterdvARB", "GL_ARB_fragment_program", 1, (PROC)stub_glGetProgramLocalParameterdv },
	{ "glGetProgramivARB", "GL_ARB_fragment_program", 1, (PROC)stub_glGetProgramiv },
	{ "glGetProgramStringARB", "GL_ARB_fragment_program", 1, (PROC)stub_glGetProgramString },
	{ "glIsProgramARB", "GL_ARB_fragment_program", 1, (PROC)stub_glIsProgram },

	//GL_ARB_vertex_buffer_object stubs
	{ "glGenBuffersARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glGenBuffers },
	{ "glDeleteBuffersARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glDeleteBuffers },
	{ "glBindBufferARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glBindBuffer },
	{ "glBufferDataARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glBufferData },
	{ "glBufferSubDataARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glBufferSubData },
	{ "glGetBufferSubDataARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glGetBufferSubData },
	{ "glMapBufferARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glMapBuffer },
	{ "glUnmapBufferARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glUnmapBuffer },
	{ "glGetBufferParameterivARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glGetBufferParameteriv },
	{ "glGetBufferPointervARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glGetBufferPointerv },
	{ "glIsBufferARB", "GL_ARB_vertex_buffer_object", 1, (PROC)stub_glIsBuffer },

	//GL_ARB_vertex_program attrib stubs
	{ "glVertexAttrib1sARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib1s },
	{ "glVertexAttrib1fARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib1f },
	{ "glVertexAttrib1dARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib1d },
	{ "glVertexAttrib2sARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib2s },
	{ "glVertexAttrib2fARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib2f },
	{ "glVertexAttrib2dARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib2d },
	{ "glVertexAttrib3sARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib3s },
	{ "glVertexAttrib3fARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib3f },
	{ "glVertexAttrib3dARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib3d },
	{ "glVertexAttrib4sARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4s },
	{ "glVertexAttrib4fARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4f },
	{ "glVertexAttrib4dARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4d },
	{ "glVertexAttrib4NubARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4Nub },
	{ "glVertexAttrib1svARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib1sv },
	{ "glVertexAttrib1fvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib1fv },
	{ "glVertexAttrib1dvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib1dv },
	{ "glVertexAttrib2svARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib2sv },
	{ "glVertexAttrib2fvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib2fv },
	{ "glVertexAttrib2dvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib2dv },
	{ "glVertexAttrib3svARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib3sv },
	{ "glVertexAttrib3fvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib3fv },
	{ "glVertexAttrib3dvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib3dv },
	{ "glVertexAttrib4bvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4bv },
	{ "glVertexAttrib4svARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4sv },
	{ "glVertexAttrib4ivARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4iv },
	{ "glVertexAttrib4ubvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4ubv },
	{ "glVertexAttrib4usvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4usv },
	{ "glVertexAttrib4uivARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4uiv },
	{ "glVertexAttrib4fvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4fv },
	{ "glVertexAttrib4dvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4dv },
	{ "glVertexAttrib4NbvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4Nbv },
	{ "glVertexAttrib4NsvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4Nsv },
	{ "glVertexAttrib4NivARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4Niv },
	{ "glVertexAttrib4NubvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4Nubv },
	{ "glVertexAttrib4NusvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4Nusv },
	{ "glVertexAttrib4NuivARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttrib4Nuiv },
	{ "glVertexAttribPointerARB", "GL_ARB_vertex_program", 1, (PROC)stub_glVertexAttribPointer },
	{ "glEnableVertexAttribArrayARB", "GL_ARB_vertex_program", 1, (PROC)stub_glEnableVertexAttribArray },
	{ "glDisableVertexAttribArrayARB", "GL_ARB_vertex_program", 1, (PROC)stub_glDisableVertexAttribArray },
	{ "glGetVertexAttribdvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glGetVertexAttribdv },
	{ "glGetVertexAttribfvARB", "GL_ARB_vertex_program", 1, (PROC)stub_glGetVertexAttribfv },
	{ "glGetVertexAttribivARB", "GL_ARB_vertex_program", 1, (PROC)stub_glGetVertexAttribiv },
	{ "glGetVertexAttribPointervARB", "GL_ARB_vertex_program", 1, (PROC)stub_glGetVertexAttribPointerv },

	//GL_EXT_framebuffer_object / core FBO stubs
	{ "glGenFramebuffers", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGenFramebuffers },
	{ "glGenFramebuffersEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGenFramebuffers },
	{ "glDeleteFramebuffers", "GL_EXT_framebuffer_object", 1, (PROC)stub_glDeleteFramebuffers },
	{ "glDeleteFramebuffersEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glDeleteFramebuffers },
	{ "glBindFramebuffer", "GL_EXT_framebuffer_object", 1, (PROC)stub_glBindFramebuffer },
	{ "glBindFramebufferEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glBindFramebuffer },
	{ "glGenRenderbuffers", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGenRenderbuffers },
	{ "glGenRenderbuffersEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGenRenderbuffers },
	{ "glDeleteRenderbuffers", "GL_EXT_framebuffer_object", 1, (PROC)stub_glDeleteRenderbuffers },
	{ "glDeleteRenderbuffersEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glDeleteRenderbuffers },
	{ "glBindRenderbuffer", "GL_EXT_framebuffer_object", 1, (PROC)stub_glBindRenderbuffer },
	{ "glBindRenderbufferEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glBindRenderbuffer },
	{ "glRenderbufferStorage", "GL_EXT_framebuffer_object", 1, (PROC)stub_glRenderbufferStorage },
	{ "glRenderbufferStorageEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glRenderbufferStorage },
	{ "glCheckFramebufferStatus", "GL_EXT_framebuffer_object", 1, (PROC)stub_glCheckFramebufferStatus },
	{ "glCheckFramebufferStatusEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glCheckFramebufferStatus },
	{ "glFramebufferTexture2D", "GL_EXT_framebuffer_object", 1, (PROC)stub_glFramebufferTexture2D },
	{ "glFramebufferTexture2DEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glFramebufferTexture2D },
	{ "glFramebufferRenderbuffer", "GL_EXT_framebuffer_object", 1, (PROC)stub_glFramebufferRenderbuffer },
	{ "glFramebufferRenderbufferEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glFramebufferRenderbuffer },
	{ "glGetFramebufferAttachmentParameteriv", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGetFramebufferAttachmentParameteriv },
	{ "glGetFramebufferAttachmentParameterivEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGetFramebufferAttachmentParameteriv },
	{ "glGetRenderbufferParameteriv", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGetRenderbufferParameteriv },
	{ "glGetRenderbufferParameterivEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGetRenderbufferParameteriv },
	{ "glGenerateMipmap", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGenerateMipmap },
	{ "glGenerateMipmapEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glGenerateMipmap },
	{ "glIsFramebuffer", "GL_EXT_framebuffer_object", 1, (PROC)stub_glIsFramebuffer },
	{ "glIsFramebufferEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glIsFramebuffer },
	{ "glIsRenderbuffer", "GL_EXT_framebuffer_object", 1, (PROC)stub_glIsRenderbuffer },
	{ "glIsRenderbufferEXT", "GL_EXT_framebuffer_object", 1, (PROC)stub_glIsRenderbuffer },

	{ NULL, NULL }
};

class CExtensionBuf
{
public:
	CExtensionBuf() : m_size( 256 ), m_cur( 0 ), m_buf( reinterpret_cast<char*>( UTIL_Alloc( m_size ) ) ) {}
	~CExtensionBuf()
	{
		UTIL_Free(m_buf);
	}
	char *CopyBuffer() const
	{
		return UTIL_AllocString( !m_cur ? "" : m_buf );
	}
	void AddExtension( const char *ext )
	{
		if (!ext) return;
		if (!D3DGlobal_GetRegistryValue(ext, "Extensions", 1)) return;
		size_t len = strlen(ext);
		CheckSpace( len + 2 );
		strcpy_s( m_buf + m_cur, len + 1, ext );
		*(m_buf + m_cur + len) = ' ';
		*(m_buf + m_cur + len + 1) = '\0';
		m_cur += len + 1;
	}
	void CheckSpace( int len )
	{
		if (m_size > m_cur + len) return;
		m_size += 256;
		m_buf = reinterpret_cast<char*>( UTIL_Realloc( m_buf, m_size ) );
	}
private:
	int m_size;
	int m_cur;
	char *m_buf; 
};

void D3DExtension_BuildExtensionsString()
{
	assert( D3DGlobal.pD3D != NULL );
	assert( D3DGlobal.pDevice != NULL );

	CExtensionBuf ExtensionBuf;
	CExtensionBuf WExtensionBuf;
	GLuint checkCaps;
	bool bCombineSupportEXT( true );
	bool bCombineSupportARB( true );

	if (D3DGlobal.maxActiveTMU > 1) ExtensionBuf.AddExtension( "GL_ARB_multitexture" );
	
	checkCaps = (D3DPTADDRESSCAPS_BORDER);
	if ((D3DGlobal.hD3DCaps.TextureAddressCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_ARB_texture_border_clamp" );
	checkCaps = (D3DPTEXTURECAPS_CUBEMAP);
	if ((D3DGlobal.hD3DCaps.TextureCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_ARB_texture_cube_map" );
	checkCaps = (D3DTEXOPCAPS_ADD);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_ARB_texture_env_add" );

	checkCaps = (D3DTEXOPCAPS_SELECTARG1);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) != checkCaps) bCombineSupportARB = false;
	checkCaps = (D3DTEXOPCAPS_MODULATE);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) != checkCaps) bCombineSupportARB = false;
	checkCaps = (D3DTEXOPCAPS_ADD);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) != checkCaps) bCombineSupportARB = false;
	checkCaps = (D3DTEXOPCAPS_ADDSIGNED);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) != checkCaps) bCombineSupportARB = false;
	checkCaps = (D3DTEXOPCAPS_LERP);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) != checkCaps) bCombineSupportARB = false;
	bCombineSupportEXT = bCombineSupportARB;
	checkCaps = (D3DTEXOPCAPS_SUBTRACT);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) != checkCaps) bCombineSupportARB = false;
	if (bCombineSupportARB) ExtensionBuf.AddExtension( "GL_ARB_texture_env_combine" );

	checkCaps = (D3DTEXOPCAPS_DOTPRODUCT3);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_ARB_texture_env_dot3" );

	checkCaps = (D3DPTADDRESSCAPS_MIRROR);
	if ((D3DGlobal.hD3DCaps.TextureAddressCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_ARB_texture_mirrored_repeat" );

	if (!(D3DGlobal.hD3DCaps.TextureCaps & D3DPTEXTURECAPS_POW2) &&
		(!(D3DGlobal.hD3DCaps.TextureCaps & D3DPTEXTURECAPS_CUBEMAP) || !(D3DGlobal.hD3DCaps.TextureCaps & D3DPTEXTURECAPS_CUBEMAP_POW2)) &&
		(!(D3DGlobal.hD3DCaps.TextureCaps & D3DPTEXTURECAPS_VOLUMEMAP) || !(D3DGlobal.hD3DCaps.TextureCaps & D3DPTEXTURECAPS_VOLUMEMAP_POW2))) {
			ExtensionBuf.AddExtension( "GL_ARB_texture_non_power_of_two" );
	}

	if ( D3DGlobal.supportsS3TC ) ExtensionBuf.AddExtension( "GL_ARB_texture_compression" );

	//we implement them at driver level
	ExtensionBuf.AddExtension( "GL_ARB_transpose_matrix" );

	checkCaps = (D3DPTADDRESSCAPS_MIRRORONCE);
	if ((D3DGlobal.hD3DCaps.TextureAddressCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_ATI_texture_mirror_once" );

#ifdef ALLOW_CHS_EXTENSIONS
	//our own specific extensions 
	//use CHS prefix (CHain Studios)
	checkCaps = (D3DPTEXTURECAPS_MIPVOLUMEMAP);
	if ((D3DGlobal.hD3DCaps.TextureCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_CHS_mipmap_texture3D" );
#endif

	//we implement them at driver level
	ExtensionBuf.AddExtension( "GL_EXT_abgr" );
	ExtensionBuf.AddExtension( "GL_EXT_bgra" );

	checkCaps = (D3DPBLENDCAPS_BLENDFACTOR);
	if ((D3DGlobal.hD3DCaps.SrcBlendCaps & checkCaps) == checkCaps) {
		if ((D3DGlobal.hD3DCaps.DestBlendCaps & checkCaps) == checkCaps) {
			ExtensionBuf.AddExtension( "GL_EXT_blend_color" );
		}
	}
	checkCaps = (D3DPMISCCAPS_BLENDOP);
	if ((D3DGlobal.hD3DCaps.PrimitiveMiscCaps & checkCaps) == checkCaps) {
		ExtensionBuf.AddExtension( "GL_EXT_blend_minmax" );
		ExtensionBuf.AddExtension( "GL_EXT_blend_subtract" );
	}
	
	//we implement them at driver level
	ExtensionBuf.AddExtension( "GL_EXT_compiled_vertex_array" );
	ExtensionBuf.AddExtension( "GL_EXT_draw_range_elements" );
	ExtensionBuf.AddExtension( "GL_EXT_multi_draw_arrays" );
	ExtensionBuf.AddExtension( "GL_EXT_fog_coord" );
	ExtensionBuf.AddExtension( "GL_EXT_packed_pixels" );
	ExtensionBuf.AddExtension( "GL_EXT_secondary_color" );

	checkCaps = (D3DPTEXTURECAPS_VOLUMEMAP);
	if ((D3DGlobal.hD3DCaps.TextureCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_EXT_texture3D" );
	if ( D3DGlobal.supportsS3TC ) ExtensionBuf.AddExtension( "GL_EXT_texture_compression_s3tc" );
	checkCaps = (D3DPTEXTURECAPS_CUBEMAP);
	if ((D3DGlobal.hD3DCaps.TextureCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_EXT_texture_cube_map" );
	
	checkCaps = (D3DTEXOPCAPS_ADD);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_EXT_texture_env_add" );
	if (bCombineSupportEXT) ExtensionBuf.AddExtension( "GL_EXT_texture_env_combine" );
	checkCaps = (D3DTEXOPCAPS_DOTPRODUCT3);
	if ((D3DGlobal.hD3DCaps.TextureOpCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_EXT_texture_env_dot3" );

	if (D3DGlobal.hD3DCaps.MaxAnisotropy > 1) ExtensionBuf.AddExtension( "GL_EXT_texture_filter_anisotropic" );

	checkCaps = (D3DPRASTERCAPS_MIPMAPLODBIAS);
	if ((D3DGlobal.hD3DCaps.RasterCaps & checkCaps) == checkCaps) {
		ExtensionBuf.AddExtension( "GL_EXT_texture_lod" );		//assume per-object bias
		ExtensionBuf.AddExtension( "GL_EXT_texture_lod_bias" );	//assume per-stage bias
	}

	ExtensionBuf.AddExtension( "GL_EXT_texture_object" );	//GL 1.0 legacy, but exists in modern drivers, therefore we add it too

	checkCaps = (D3DSTENCILCAPS_TWOSIDED);
	if ((D3DGlobal.hD3DCaps.StencilCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_EXT_stencil_two_side" );
	checkCaps = (D3DSTENCILCAPS_INCRSAT|D3DSTENCILCAPS_DECRSAT);
	if ((D3DGlobal.hD3DCaps.StencilCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_EXT_stencil_wrap" );

	checkCaps = (D3DPTADDRESSCAPS_MIRROR);
	if ((D3DGlobal.hD3DCaps.TextureAddressCaps & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_IBM_texture_mirrored_repeat" );


	checkCaps = (D3DPBLENDCAPS_SRCCOLOR|D3DPBLENDCAPS_INVSRCCOLOR);
	if ((D3DGlobal.hD3DCaps.SrcBlendCaps & checkCaps) == checkCaps) {
		checkCaps = (D3DPBLENDCAPS_DESTCOLOR|D3DPBLENDCAPS_INVDESTCOLOR);
		if ((D3DGlobal.hD3DCaps.DestBlendCaps & checkCaps) == checkCaps) {
			ExtensionBuf.AddExtension( "GL_NV_blend_square" );
		}
	}

	//we implement it at driver level
	ExtensionBuf.AddExtension( "GL_NV_texgen_reflection" );

//	checkCaps = (D3DCAPS2_CANAUTOGENMIPMAP);
	//if ((D3DGlobal.hD3DCaps.Caps2 & checkCaps) == checkCaps) ExtensionBuf.AddExtension( "GL_SGIS_generate_mipmap" );
	ExtensionBuf.AddExtension( "GL_SGIS_generate_mipmap" );

	// Extensions needed by KOTOR2 — all three required for correct geometry render path
	ExtensionBuf.AddExtension( "GL_ARB_vertex_buffer_object" );
	ExtensionBuf.AddExtension( "GL_ARB_vertex_program" );
	ExtensionBuf.AddExtension( "GL_ARB_fragment_program" );
	ExtensionBuf.AddExtension( "GL_EXT_texture_rectangle" );
	ExtensionBuf.AddExtension( "GL_ARB_texture_rectangle" );
	ExtensionBuf.AddExtension( "GL_ARB_multisample" );
	ExtensionBuf.AddExtension( "GL_ARB_depth_texture" );

	//For Quake2 that won't use ARB extension
	if (D3DGlobal.maxActiveTMU > 1) ExtensionBuf.AddExtension( "GL_SGIS_multitexture" );

	//an alias to GL_EXT_multi_draw_arrays
	ExtensionBuf.AddExtension( "GL_SUN_multi_draw_arrays" );

	//we implement it at driver level
	ExtensionBuf.AddExtension( "WGL_ARB_extensions_string" );
	ExtensionBuf.AddExtension( "WGL_ARB_pixel_format" );
	ExtensionBuf.AddExtension( "WGL_EXT_swap_control" );

	//add WGL extensions
	WExtensionBuf.AddExtension( "WGL_ARB_extensions_string" );
	WExtensionBuf.AddExtension( "WGL_ARB_pixel_format" );
	WExtensionBuf.AddExtension( "WGL_EXT_swap_control" );

	D3DGlobal.szExtensions = ExtensionBuf.CopyBuffer();
	D3DGlobal.szWExtensions = WExtensionBuf.CopyBuffer();
}

//=========================================
// wglGetProcAddress
//-----------------------------------------
// Return a requested extension proc address
//=========================================
OPENGL_API PROC WINAPI wrap_wglGetProcAddress( LPCSTR s )
{
	tracePrintf("wglGetProcAddress(\"%s\")\n", s);
	static size_t stubAddress = 0xBAD00000;
	const char *pszDisabledExt = NULL;

	for (int i = 0; ; ++i) {
		// no more entrypoints
		if (!glext_EntryPoints[i].name) 
			break;

		if (glext_EntryPoints[i].enabled < 0)
			glext_EntryPoints[i].enabled = D3DGlobal_GetRegistryValue(glext_EntryPoints[i].extname, "Extensions", 1);

		if (!strcmp(s, glext_EntryPoints[i].name)) {
			if (!glext_EntryPoints[i].enabled) {
				pszDisabledExt = glext_EntryPoints[i].extname;
				break;
			} else {
				logPrintf("wglGetProcAddress: queried proc '%s'\n", s);
				return glext_EntryPoints[i].func;
			}
		}
	}

	if (pszDisabledExt)
		logPrintf("WARNING: wglGetProcAddress: queried disabled proc '%s' (extension '%s')\n", s, pszDisabledExt);
	else
		logPrintf("WARNING: wglGetProcAddress: queried unknown proc '%s'\n", s);

	return NULL;
}

OPENGL_API PROC WINAPI wrap_wglGetDefaultProcAddress( LPCSTR s )
{
	return wrap_wglGetProcAddress(s);
}

