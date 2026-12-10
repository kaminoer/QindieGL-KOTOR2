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
#include "d3d_utils.hpp"

//==================================================================================
// Wrapper Log
//----------------------------------------------------------------------------------
// Log all internal errors into text file.
// Logging is DEFERRED: the log file is only opened when F11 is pressed at runtime.
// This avoids per-call fflush overhead that can tank FPS.
//==================================================================================
static FILE *g_fpLog = nullptr;
static const char s_szLogFileName[] = WRAPPER_GL_SHORT_NAME_STRING ".log";
static char *log_string = nullptr;
static const size_t c_LogStringSize = 8192; //8 kbytes
bool g_bLogEnabled = false;  // toggled by F11

static void logInit()
{
	// Only allocate the format buffer — don't open the file yet.
	if (!log_string)
	{
		log_string = reinterpret_cast<char*>( UTIL_Alloc(c_LogStringSize) );
		assert(log_string != NULL);
	}
}

void logEnable()
{
	if (g_fpLog)
		return;

	g_bLogEnabled = true;

	if ( fopen_s( &g_fpLog, s_szLogFileName, "w" ) )
		return;

	char timeBuf[64];
	time_t t;
	memset(&t, 0, sizeof(t));
	time(&t);
	memset(timeBuf, 0, sizeof(timeBuf));
	ctime_s(timeBuf,sizeof(timeBuf),&t);

	fprintf(g_fpLog,"=======================================================================\n");
	fprintf(g_fpLog," " WRAPPER_GL_SHORT_NAME_STRING " wrapper initialized at %s",timeBuf);
	fprintf(g_fpLog,"=======================================================================\n");

	fprintf(g_fpLog, "\n");
	fflush(g_fpLog);
}

static void logShutdown()
{
	if (g_fpLog) {
		time_t t;
		memset(&t, 0, sizeof(t));
		time(&t);
		char timeBuf[64];
		memset(timeBuf, 0, sizeof(timeBuf));
		ctime_s(timeBuf,sizeof(timeBuf),&t);

		fprintf(g_fpLog,"=======================================================================\n");
		fprintf(g_fpLog," " WRAPPER_GL_SHORT_NAME_STRING " wrapper shutdown at %s",timeBuf);
		fprintf(g_fpLog,"=======================================================================\n");

		fclose(g_fpLog);
		g_fpLog = NULL;
	}

	if (log_string)
	{
		UTIL_Free(log_string);
		log_string = NULL;
	}
}

void logPrintf( const char *fmt, ... )
{
	if (!g_fpLog)
		return;

	va_list argptr;
	va_start(argptr,fmt);
	_vsnprintf_s(log_string,c_LogStringSize,c_LogStringSize-1,fmt,argptr);
	va_end(argptr);

	fprintf(g_fpLog, "%s", log_string);
	fflush(g_fpLog);
}

//==================================================================================
// Trace Logging
//----------------------------------------------------------------------------------
// Verbose GL call trace for debugging game compatibility issues.
// Enabled by registry key HKCU\SOFTWARE\Crystice Softworks\QindieGL\Settings\TraceLog = 1
//==================================================================================
bool g_bTraceLog = false;
static FILE *g_fpTraceLog = nullptr;
static char *trace_string = nullptr;
static const char s_szTraceLogFileName[] = WRAPPER_GL_SHORT_NAME_STRING "_trace.log";

static void traceInit()
{
	if (g_fpTraceLog)
		return;

	if (!trace_string)
	{
		trace_string = reinterpret_cast<char*>( UTIL_Alloc(c_LogStringSize) );
		assert(trace_string != NULL);
	}

	if ( fopen_s( &g_fpTraceLog, s_szTraceLogFileName, "w" ) )
		return;

	fprintf(g_fpTraceLog, "=== " WRAPPER_GL_SHORT_NAME_STRING " GL Call Trace ===\n\n");
	fflush(g_fpTraceLog);
}

static void traceShutdown()
{
	if (g_fpTraceLog) {
		fprintf(g_fpTraceLog, "\n=== Trace End ===\n");
		fclose(g_fpTraceLog);
		g_fpTraceLog = nullptr;
	}
	if (trace_string)
	{
		UTIL_Free(trace_string);
		trace_string = nullptr;
	}
}

void tracePrintfImpl( const char *fmt, ... )
{
	if (!g_bTraceLog || !g_fpTraceLog)
		return;

	va_list argptr;
	va_start(argptr,fmt);
	_vsnprintf_s(trace_string,c_LogStringSize,c_LogStringSize-1,fmt,argptr);
	va_end(argptr);

	fprintf(g_fpTraceLog, "%s", trace_string);
	fflush(g_fpTraceLog);
}

//=========================================
// KOTOR Borderless Ultrawide Runtime Patcher
//-----------------------------------------
// Patches the decrypted swkotor.exe in memory
// for borderless fullscreen at any resolution.
// Reads Width/Height from swkotor.ini.
//
// The Steam exe has DRM that encrypts .text on disk.
// At DLL_PROCESS_ATTACH time, .text is still encrypted,
// so we spawn a thread that polls until the DRM decrypts
// it, then applies patches before the game's init code runs.
//=========================================

HANDLE g_hPatchDone = NULL; // signaled when patches are applied (or skipped)

// Dedicated patch log — written regardless of F11 trace state
static FILE *g_fpPatchLog = nullptr;

static void patchLogOpen()
{
	if (!g_fpPatchLog)
		fopen_s(&g_fpPatchLog, WRAPPER_GL_SHORT_NAME_STRING "_patches.log", "w");
}

static void patchLogClose()
{
	if (g_fpPatchLog) { fclose(g_fpPatchLog); g_fpPatchLog = nullptr; }
}

static void patchLog(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if (g_fpPatchLog) { vfprintf(g_fpPatchLog, fmt, ap); fflush(g_fpPatchLog); }
	va_end(ap);
	// Also forward to the main log in case it happens to be open
	va_start(ap, fmt);
	if (g_fpLog) { vfprintf(g_fpLog, fmt, ap); fflush(g_fpLog); }
	va_end(ap);
}

static bool PatchMemory(LPVOID addr, const void *patch, SIZE_T len,
                        const BYTE *expected, SIZE_T expLen, const char *name)
{
	if (expected && expLen > 0) {
		if (memcmp(addr, expected, expLen) != 0) {
			patchLog("KOTOR Patcher: [SKIP] %s - bytes don't match (wrong version or already patched)\n", name);
			return false;
		}
	}
	DWORD oldProtect;
	if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &oldProtect)) {
		patchLog("KOTOR Patcher: [FAIL] %s - VirtualProtect failed (%lu)\n", name, GetLastError());
		return false;
	}
	memcpy(addr, patch, len);
	VirtualProtect(addr, len, oldProtect, &oldProtect);
	patchLog("KOTOR Patcher: [OK]   %s\n", name);
	return true;
}

// QindieGL.ini next to the game exe (the global settings aren't loaded yet in DllMain)
static int GetKotorIniInt( const char *section, const char *key, int defaultValue )
{
	char iniPath[MAX_PATH];
	if (!GetModuleFileNameA(nullptr, iniPath, MAX_PATH))
		return defaultValue;
	char *lastSlash = strrchr(iniPath, '\\');
	if (!lastSlash)
		return defaultValue;
	lastSlash[1] = '\0';
	strncat_s(iniPath, "QindieGL.ini", MAX_PATH - 1);
	return (int)GetPrivateProfileIntA(section, key, defaultValue, iniPath);
}

static void ApplyKotorPatches()
{
	patchLogOpen();
	patchLog("KOTOR Patcher: Applying culling patches\n");

	// ---- Frustum / Distance / Occlusion culling disable ----

	// Patch A: Screen-size + occlusion culling (FUN_00859b50)
	// Returns byte in AL: 0=culled, 1=visible.  Make it always return 1.
	// Original prologue: 55 8B EC  (PUSH EBP; MOV EBP,ESP)
	// Patched:           B0 01 C3  (MOV AL,1; RET)
	{
		BYTE expected[] = { 0x55, 0x8B, 0xEC };
		BYTE patch[]    = { 0xB0, 0x01, 0xC3 };
		PatchMemory((LPVOID)0x00859B50, patch, sizeof(patch),
		            expected, sizeof(expected), "Screen-size/occlusion culling (always visible)");
	}

	// Patch B: AABB distance/shadow culling (FUN_008985e0)
	// Returns DWORD: 0=culled, 1=visible.  Make it always return 1.
	// Original prologue: 55 8B EC 83 EC 18  (PUSH EBP; MOV EBP,ESP; SUB ESP,0x18)
	// Patched:           B8 01000000 C3     (MOV EAX,1; RET)
	{
		BYTE expected[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18 };
		BYTE patch[]    = { 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 };
		PatchMemory((LPVOID)0x008985E0, patch, sizeof(patch),
		            expected, sizeof(expected), "AABB distance culling (always visible)");
	}

	// Patch C: Scene render distance culling in FUN_0085ab60
	// At 0x0085AC8B: JZ near (0F 84 87000000) skips distance check when DAT_009f68dc==0
	// Change to: JMP near (E9 88000000 90) so distance check is ALWAYS skipped.
	{
		BYTE expected[] = { 0x0F, 0x84, 0x87, 0x00, 0x00, 0x00 };
		BYTE patch[]    = { 0xE9, 0x88, 0x00, 0x00, 0x00, 0x90 };
		PatchMemory((LPVOID)0x0085AC8B, patch, sizeof(patch),
		            expected, sizeof(expected), "Scene render distance cull (opaque pass)");
	}

	// Patch D: Scene render distance culling in FUN_0085aed0
	// At 0x0085B0CE: JZ short (74 3A) skips distance check when DAT_009f68dc==0
	// Change to: JMP short (EB 3A) so it is ALWAYS skipped.
	{
		BYTE expected[] = { 0x74, 0x3A };
		BYTE patch[]    = { 0xEB, 0x3A };
		PatchMemory((LPVOID)0x0085B0CE, patch, sizeof(patch),
		            expected, sizeof(expected), "Scene render distance cull (light pass)");
	}

	// Patch E: Extra distance limit in FUN_0085aed0
	// At 0x0085B06A: JMP back to loop (E9 BEFEFFFF) skips object when beyond _DAT_009a2d5c
	// NOP it out so the object always falls through to the render path.
	{
		BYTE expected[] = { 0xE9, 0xBE, 0xFE, 0xFF, 0xFF };
		BYTE patch[]    = { 0x90, 0x90, 0x90, 0x90, 0x90 };
		PatchMemory((LPVOID)0x0085B06A, patch, sizeof(patch),
		            expected, sizeof(expected), "Scene render extra distance limit (disabled)");
	}

	// ---- Software gamma pass (FUN_00829250) ----
	// Before every SwapBuffers the main loop copies the whole backbuffer into a
	// texture and redraws it through an ARB fragment program doing POW(rgb, gamma)
	// whenever the Brightness slider gives gamma != 1.0. Fragment programs are
	// stubbed here, so the pass changes nothing on screen, but each glCopyTexSubImage2D
	// is a full GPU->CPU->GPU round trip of the backbuffer. Remix tonemaps on its own.
	// At 0x008292D7: JP +5 (7A 05) enters the pass; NOP it so the following JMP skips it.
	if (GetKotorIniInt("Performance", "SkipGammaPass", 1))
	{
		BYTE expected[] = { 0x7A, 0x05, 0xE9, 0x47, 0x03, 0x00, 0x00 };
		BYTE patch[]    = { 0x90, 0x90 };
		PatchMemory((LPVOID)0x008292D7, patch, sizeof(patch),
		            expected, sizeof(expected), "Software gamma pass (skipped, no per-frame backbuffer copy)");
	}

	patchLog("KOTOR Patcher: Done.\n");
}

// Thread that waits for Steam DRM to decrypt .text, then patches
static DWORD WINAPI KotorPatchThread(LPVOID param)
{
	// Poll VA 0x005F0C60 (IsValidResolution) for the decrypted signature.
	// The first 4 bytes should be  8B 44 24 04  (MOV EAX,[ESP+4]) once decrypted.
	const BYTE decryptedSig[] = { 0x8B, 0x44, 0x24, 0x04 };
	volatile BYTE *pCheck = (volatile BYTE *)0x005F0C60;

	patchLogOpen();
	patchLog("KOTOR Patcher: Waiting for .text decryption...\n");

	for (int i = 0; i < 10000; i++) { // up to ~10 seconds
		if (pCheck[0] == decryptedSig[0] && pCheck[1] == decryptedSig[1] &&
		    pCheck[2] == decryptedSig[2] && pCheck[3] == decryptedSig[3]) {
			patchLog("KOTOR Patcher: .text decrypted after ~%d ms\n", i);
			ApplyKotorPatches();
			patchLogClose();
			SetEvent(g_hPatchDone);
			return 0;
		}
		Sleep(1);
	}

	patchLog("KOTOR Patcher: TIMEOUT waiting for .text decryption (DRM-free exe or wrong version?)\n");
	ApplyKotorPatches();
	patchLogClose();
	SetEvent(g_hPatchDone);
	return 1;
}

// True when [addr, addr+len) lies inside the main executable's image, i.e. the
// host really is the KOTOR build the fixed addresses below were taken from.
static bool InMainImage( DWORD_PTR addr, SIZE_T len )
{
	BYTE *base = (BYTE*)GetModuleHandle(NULL);
	if (!base) return false;
	IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER*)base;
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
	IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
	DWORD_PTR lo = (DWORD_PTR)base;
	DWORD_PTR hi = lo + nt->OptionalHeader.SizeOfImage;
	return addr >= lo && addr + len <= hi;
}

static void StartKotorPatcher()
{
	if (!InMainImage(0x005F0C60, 4) || !InMainImage(0x00859B50, 3) || !InMainImage(0x0085B0CE, 2)) {
		// not the KOTOR executable these addresses belong to
		SetEvent(g_hPatchDone);
		return;
	}

	// First try patching directly (works for DRM-free / GOG exe)
	const BYTE decryptedSig[] = { 0x8B, 0x44, 0x24, 0x04 };
	// The Steam exe has different code at 0x5F0C60 and is never encrypted, so the
	// signature never shows up and the thread below used to time out after ~10 s
	// (stalling wglCreateContext). Readable patch sites mean .text is ready.
	const BYTE patchSitePrologue[] = { 0x55, 0x8B, 0xEC };
	if (memcmp((void*)0x005F0C60, decryptedSig, 4) == 0 ||
		memcmp((void*)0x00859B50, patchSitePrologue, 3) == 0) {
		ApplyKotorPatches();
		patchLogClose();
		SetEvent(g_hPatchDone);
		return;
	}

	// DRM-encrypted — spawn a thread to wait for decryption
	patchLogOpen();
	patchLog("KOTOR Patcher: .text appears encrypted, spawning deferred patch thread\n");
	patchLogClose();
	HANDLE hThread = CreateThread(NULL, 0, KotorPatchThread, NULL, 0, NULL);
	if (hThread) CloseHandle(hThread);
}

//=========================================
// Crash Handler
//-----------------------------------------
// Uses a Vectored Exception Handler (VEH) which fires BEFORE
// any SEH or UEF and can't be overridden by other modules.
// Also hooks ExitProcess to detect clean shutdowns.
//=========================================

static volatile LONG s_crashHandlerFired = 0;

static void DumpCrashInfo(EXCEPTION_POINTERS *ep, const char *source)
{
	if (!ep || !ep->ExceptionRecord || !ep->ContextRecord) return;

	DWORD code = ep->ExceptionRecord->ExceptionCode;
	PVOID addr = ep->ExceptionRecord->ExceptionAddress;
	DWORD eip  = ep->ContextRecord->Eip;

	// Find which module the crash is in
	HMODULE hCrashMod = nullptr;
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	                   (LPCSTR)addr, &hCrashMod);
	char modName[MAX_PATH] = "<unknown>";
	if (hCrashMod)
		GetModuleFileNameA(hCrashMod, modName, MAX_PATH);

	DWORD offset = hCrashMod ? (DWORD)((BYTE*)addr - (BYTE*)hCrashMod) : 0;

	logPrintf("\n!!! CRASH DETECTED [%s] !!!\n", source);
	logPrintf("  Exception code: 0x%08X\n", code);
	logPrintf("  Address:        %p (module+0x%X)\n", addr, offset);
	logPrintf("  EIP:            0x%08X\n", eip);
	logPrintf("  Module:         %s (base %p)\n", modName, hCrashMod);
	logPrintf("  EAX=%08X EBX=%08X ECX=%08X EDX=%08X\n",
	          ep->ContextRecord->Eax, ep->ContextRecord->Ebx,
	          ep->ContextRecord->Ecx, ep->ContextRecord->Edx);
	logPrintf("  ESI=%08X EDI=%08X ESP=%08X EBP=%08X\n",
	          ep->ContextRecord->Esi, ep->ContextRecord->Edi,
	          ep->ContextRecord->Esp, ep->ContextRecord->Ebp);

	// Dump a few stack words
	DWORD *pStack = (DWORD *)(DWORD_PTR)ep->ContextRecord->Esp;
	logPrintf("  Stack:");
	__try {
		for (int i = 0; i < 16; i++)
			logPrintf(" %08X", pStack[i]);
	} __except(EXCEPTION_EXECUTE_HANDLER) {
		logPrintf(" <fault>");
	}
	logPrintf("\n");

	// Read IAT entry at crash time to see if it's still valid
	__try {
		DWORD iatVal = *(DWORD*)0x986354;
		logPrintf("  [0x986354] at crash time = 0x%08X\n", iatVal);
	} __except(EXCEPTION_EXECUTE_HANDLER) {
		logPrintf("  [0x986354] at crash time = <fault reading>\n");
	}

	// Check debug registers to see if watchpoint is still active
	logPrintf("  DR0=%08X DR1=%08X DR2=%08X DR3=%08X DR6=%08X DR7=%08X\n",
	          ep->ContextRecord->Dr0, ep->ContextRecord->Dr1,
	          ep->ContextRecord->Dr2, ep->ContextRecord->Dr3,
	          ep->ContextRecord->Dr6, ep->ContextRecord->Dr7);

	// Also write to trace log
	tracePrintf("\n!!! CRASH at %p (0x%08X) in %s [%s] !!!\n", addr, code, modName, source);
}

// VEH handler — fires first, can't be overridden
static LONG WINAPI QindieGL_VEH(EXCEPTION_POINTERS *ep)
{
	if (ep && ep->ExceptionRecord) {
		DWORD code = ep->ExceptionRecord->ExceptionCode;

		// Hardware breakpoint (DR0 watchpoint on IAT entry)
		if (code == EXCEPTION_SINGLE_STEP) {
			DWORD dr6 = ep->ContextRecord->Dr6;
			if (dr6 & 1) { // DR0 triggered — write to [0x986354]
				DWORD iatValue = 0;
				__try { iatValue = *(DWORD*)0x986354; } __except(EXCEPTION_EXECUTE_HANDLER) {}
				logPrintf("\n!!! IAT WRITE on [0x986354] (glCopyTexSubImage2D) !!!\n");
				logPrintf("  New value: 0x%08X\n", iatValue);
				logPrintf("  EIP (after write): 0x%08X\n", ep->ContextRecord->Eip);
				HMODULE hMod = nullptr;
				GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				                   (LPCSTR)(DWORD_PTR)ep->ContextRecord->Eip, &hMod);
				char modName[MAX_PATH] = "<unknown>";
				if (hMod) GetModuleFileNameA(hMod, modName, MAX_PATH);
				logPrintf("  Module: %s (base %p)\n", modName, hMod);
				logPrintf("  EAX=%08X EBX=%08X ECX=%08X EDX=%08X\n",
				          ep->ContextRecord->Eax, ep->ContextRecord->Ebx,
				          ep->ContextRecord->Ecx, ep->ContextRecord->Edx);
				logPrintf("  ESI=%08X EDI=%08X ESP=%08X EBP=%08X\n",
				          ep->ContextRecord->Esi, ep->ContextRecord->Edi,
				          ep->ContextRecord->Esp, ep->ContextRecord->Ebp);
				DWORD *pStack = (DWORD *)(DWORD_PTR)ep->ContextRecord->Esp;
				logPrintf("  Stack:");
				__try {
					for (int i = 0; i < 16; i++)
						logPrintf(" %08X", pStack[i]);
				} __except(EXCEPTION_EXECUTE_HANDLER) {
					logPrintf(" <fault>");
				}
				logPrintf("\n");
				ep->ContextRecord->Dr6 = 0; // clear debug status
				return EXCEPTION_CONTINUE_EXECUTION;
			}
		}

		// Only log fatal exceptions, not benign ones like breakpoints or C++ exceptions
		if (code == EXCEPTION_ACCESS_VIOLATION ||
		    code == EXCEPTION_STACK_OVERFLOW ||
		    code == EXCEPTION_ILLEGAL_INSTRUCTION ||
		    code == EXCEPTION_INT_DIVIDE_BY_ZERO ||
		    code == EXCEPTION_PRIV_INSTRUCTION ||
		    code == EXCEPTION_IN_PAGE_ERROR) {
			if (InterlockedCompareExchange(&s_crashHandlerFired, 1, 0) == 0) {
				DumpCrashInfo(ep, "VEH");
			}
		}
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

// UEF handler — fallback
static LPTOP_LEVEL_EXCEPTION_FILTER s_prevExFilter = nullptr;
static LONG WINAPI QindieGL_UEF(EXCEPTION_POINTERS *ep)
{
	if (InterlockedCompareExchange(&s_crashHandlerFired, 1, 0) == 0) {
		DumpCrashInfo(ep, "UEF");
	}
	if (s_prevExFilter)
		return s_prevExFilter(ep);
	return EXCEPTION_CONTINUE_SEARCH;
}

// Hook ExitProcess to detect clean exits
typedef VOID (WINAPI *pfnExitProcess)(UINT);
static pfnExitProcess s_realExitProcess = nullptr;
static VOID WINAPI Hooked_ExitProcess(UINT uExitCode)
{
	logPrintf("\n!!! ExitProcess(%u) called !!!\n", uExitCode);
	tracePrintf("\n!!! ExitProcess(%u) called !!!\n", uExitCode);
	if (s_realExitProcess)
		s_realExitProcess(uExitCode);
	// Should never reach here, but just in case:
	ExitProcess(uExitCode);
}

static void InstallCrashHandlers()
{
	// VEH — highest priority
	AddVectoredExceptionHandler(1, QindieGL_VEH);

	// UEF — fallback
	s_prevExFilter = SetUnhandledExceptionFilter(QindieGL_UEF);

	// ExitProcess hook is installed separately after PatchIATEntry is available
}

//=========================================
// GDI32 IAT Hooking
//-----------------------------------------
// Some games (KOTOR2) import ChoosePixelFormat, SetPixelFormat,
// DescribePixelFormat, and SwapBuffers from GDI32.dll instead of
// opengl32.dll. GDI32 routes these through the real OpenGL ICD,
// which our wrapper doesn't implement. We patch the IAT of the
// calling module to redirect these to our wrapper functions.
//=========================================
#include <DbgHelp.h>
#include <Psapi.h>
#pragma comment(lib, "DbgHelp.lib")

// Forward declarations of our wrapper functions (defined in d3d_global.cpp)
OPENGL_API int   WINAPI wrap_wglChoosePixelFormat( HDC, PIXELFORMATDESCRIPTOR* );
OPENGL_API int   WINAPI wrap_wglDescribePixelFormat( HDC, int, UINT, LPPIXELFORMATDESCRIPTOR );
OPENGL_API int   WINAPI wrap_wglGetPixelFormat( HDC );
OPENGL_API BOOL  WINAPI wrap_wglSetPixelFormat( HDC, int, CONST PIXELFORMATDESCRIPTOR* );
OPENGL_API BOOL  WINAPI wrap_wglSwapBuffers( HDC );

static bool PatchIATEntry( HMODULE hModule, const char *dllName, const char *funcName, FARPROC newFunc )
{
	ULONG size = 0;
	PIMAGE_IMPORT_DESCRIPTOR pImportDesc = (PIMAGE_IMPORT_DESCRIPTOR)
		ImageDirectoryEntryToData( hModule, TRUE, IMAGE_DIRECTORY_ENTRY_IMPORT, &size );
	if (!pImportDesc) return false;

	for ( ; pImportDesc->Name; pImportDesc++ ) {
		const char *moduleName = (const char *)((BYTE *)hModule + pImportDesc->Name);
		if (_stricmp( moduleName, dllName ) != 0) continue;

		PIMAGE_THUNK_DATA pThunk  = (PIMAGE_THUNK_DATA)((BYTE *)hModule + pImportDesc->FirstThunk);
		PIMAGE_THUNK_DATA pOrigThunk = (PIMAGE_THUNK_DATA)((BYTE *)hModule + pImportDesc->OriginalFirstThunk);

		for ( ; pThunk->u1.Function; pThunk++, pOrigThunk++ ) {
			if (pOrigThunk->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue; // skip ordinal imports

			PIMAGE_IMPORT_BY_NAME pImport = (PIMAGE_IMPORT_BY_NAME)((BYTE *)hModule + pOrigThunk->u1.AddressOfData);
			if (strcmp( (const char *)pImport->Name, funcName ) == 0) {
				DWORD oldProtect;
				if (VirtualProtect( &pThunk->u1.Function, sizeof(FARPROC), PAGE_READWRITE, &oldProtect )) {
					pThunk->u1.Function = (DWORD_PTR)newFunc;
					VirtualProtect( &pThunk->u1.Function, sizeof(FARPROC), oldProtect, &oldProtect );
					return true;
				}
			}
		}
	}
	return false;
}

static void HookGDI32PixelFormatFunctions()
{
	HMODULE hExe = GetModuleHandle( NULL );
	int hooked = 0;

	if (PatchIATEntry( hExe, "GDI32.dll", "SwapBuffers", (FARPROC)wrap_wglSwapBuffers )) {
		logPrintf("IAT Hook: GDI32!SwapBuffers -> wrap_wglSwapBuffers\n");
		hooked++;
	}
	if (PatchIATEntry( hExe, "GDI32.dll", "ChoosePixelFormat", (FARPROC)wrap_wglChoosePixelFormat )) {
		logPrintf("IAT Hook: GDI32!ChoosePixelFormat -> wrap_wglChoosePixelFormat\n");
		hooked++;
	}
	if (PatchIATEntry( hExe, "GDI32.dll", "DescribePixelFormat", (FARPROC)wrap_wglDescribePixelFormat )) {
		logPrintf("IAT Hook: GDI32!DescribePixelFormat -> wrap_wglDescribePixelFormat\n");
		hooked++;
	}
	if (PatchIATEntry( hExe, "GDI32.dll", "SetPixelFormat", (FARPROC)wrap_wglSetPixelFormat )) {
		logPrintf("IAT Hook: GDI32!SetPixelFormat -> wrap_wglSetPixelFormat\n");
		hooked++;
	}
	// Also try GetPixelFormat
	if (PatchIATEntry( hExe, "GDI32.dll", "GetPixelFormat", (FARPROC)wrap_wglGetPixelFormat )) {
		logPrintf("IAT Hook: GDI32!GetPixelFormat -> wrap_wglGetPixelFormat\n");
		hooked++;
	}

	// Also hook IATs of all loaded DLLs (e.g. binkw32.dll may also call SwapBuffers)
	HMODULE hMods[256];
	DWORD cbNeeded;
	if (EnumProcessModules( GetCurrentProcess(), hMods, sizeof(hMods), &cbNeeded )) {
		int modCount = cbNeeded / sizeof(HMODULE);
		for (int i = 0; i < modCount; i++) {
			if (hMods[i] == hExe) continue; // already done
			char modName[MAX_PATH];
			if (GetModuleFileNameA( hMods[i], modName, MAX_PATH )) {
				if (PatchIATEntry( hMods[i], "GDI32.dll", "SwapBuffers", (FARPROC)wrap_wglSwapBuffers )) {
					logPrintf("IAT Hook: %s!GDI32.SwapBuffers redirected\n", modName);
					hooked++;
				}
			}
		}
	}

	logPrintf("IAT Hook: %d GDI32 functions redirected\n", hooked);

	// Inline hook GDI32!SwapBuffers as a fallback catch-all.
	// This catches calls via GetProcAddress or any path that bypasses the IAT.
	HMODULE hGDI32 = GetModuleHandleA("gdi32.dll");
	if (hGDI32) {
		FARPROC pRealSwap = GetProcAddress(hGDI32, "SwapBuffers");
		if (pRealSwap) {
			// Write a 5-byte JMP rel32 at the start of the real SwapBuffers
			DWORD oldProtect;
			if (VirtualProtect((LPVOID)pRealSwap, 5, PAGE_EXECUTE_READWRITE, &oldProtect)) {
				BYTE *pTarget = (BYTE *)pRealSwap;
				DWORD relAddr = (DWORD)(DWORD_PTR)wrap_wglSwapBuffers - (DWORD)(DWORD_PTR)pTarget - 5;
				pTarget[0] = 0xE9; // JMP rel32
				memcpy(pTarget + 1, &relAddr, 4);
				VirtualProtect((LPVOID)pRealSwap, 5, oldProtect, &oldProtect);
				FlushInstructionCache(GetCurrentProcess(), (LPVOID)pRealSwap, 5);
				logPrintf("Inline Hook: GDI32!SwapBuffers @ %p -> wrap_wglSwapBuffers @ %p\n", pRealSwap, wrap_wglSwapBuffers);
			} else {
				logPrintf("Inline Hook: VirtualProtect on GDI32!SwapBuffers failed\n");
			}
		}
	}
}

//=========================================
// Startup timeline
//-----------------------------------------
// Writes QindieGL_startup.log: milestones (context and device creation, first
// SwapBuffers) and, every 100 ms until the first SwapBuffers, where the main
// thread is: the current instruction and the return addresses into the game
// executable found on its stack (a heuristic call stack, for Ghidra).
//=========================================
static LARGE_INTEGER s_startupT0, s_startupFreq;
static HANDLE s_startupMainThread = nullptr;
static volatile LONG s_startupDone = 0;
static FILE *s_startupLog = nullptr;
static CRITICAL_SECTION s_startupLock;

static double StartupSeconds()
{
	LARGE_INTEGER t;
	QueryPerformanceCounter( &t );
	return (double)(t.QuadPart - s_startupT0.QuadPart) / (double)s_startupFreq.QuadPart;
}

void StartupMark( const char *fmt, ... )
{
	if (!s_startupLog)
		return;
	char buf[512];
	va_list args;
	va_start( args, fmt );
	_vsnprintf_s( buf, sizeof(buf), _TRUNCATE, fmt, args );
	va_end( args );
	EnterCriticalSection( &s_startupLock );
	if (s_startupLog) {
		fprintf( s_startupLog, "%8.3f  %s\n", StartupSeconds(), buf );
		fflush( s_startupLog );
	}
	LeaveCriticalSection( &s_startupLock );
}

void StartupFinish()
{
	if (InterlockedExchange( &s_startupDone, 1 ))
		return;
	StartupMark( "first SwapBuffers, startup timeline done" );
}

static DWORD WINAPI StartupSamplerThread( LPVOID )
{
	BYTE *base = (BYTE*)GetModuleHandle( NULL );
	IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
	const DWORD exeLo = (DWORD)(DWORD_PTR)base, exeHi = exeLo + nt->OptionalHeader.SizeOfImage;

	while (!s_startupDone && StartupSeconds() < 90.0) {
		Sleep( 100 );
		if (s_startupDone)
			break;
		// only plain memory reads while the main thread is suspended: it may hold the
		// loader or heap lock
		DWORD frames[10];
		int numFrames = 0;
		CONTEXT ctx;
		memset( &ctx, 0, sizeof(ctx) );
		ctx.ContextFlags = CONTEXT_CONTROL;
		if (SuspendThread( s_startupMainThread ) == (DWORD)-1)
			break;
		const BOOL gotContext = GetThreadContext( s_startupMainThread, &ctx );
		if (gotContext) {
			__try {
				const DWORD *sp = (const DWORD*)(DWORD_PTR)ctx.Esp;
				for (int i = 0; i < 8192 && numFrames < 10; ++i) {
					const DWORD v = sp[i];
					if (v > exeLo + 0x1000 && v < exeHi)
						frames[numFrames++] = v;
				}
			} __except (EXCEPTION_EXECUTE_HANDLER) {
			}
		}
		ResumeThread( s_startupMainThread );
		if (!gotContext)
			continue;

		char where[MAX_PATH + 32] = "?";
		HMODULE mod = nullptr;
		if (GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
								(LPCSTR)(DWORD_PTR)ctx.Eip, &mod ) && mod) {
			char path[MAX_PATH];
			GetModuleFileNameA( mod, path, sizeof(path) );
			const char *name = strrchr( path, '\\' );
			_snprintf_s( where, sizeof(where), _TRUNCATE, "%s+0x%X", name ? name + 1 : path, (DWORD)(ctx.Eip - (DWORD)(DWORD_PTR)mod) );
		}
		char stack[160] = "";
		for (int i = 0; i < numFrames; ++i) {
			char item[16];
			_snprintf_s( item, sizeof(item), _TRUNCATE, " %06X", frames[i] );
			strcat_s( stack, sizeof(stack), item );
		}
		StartupMark( "sample  eip %08X %-40s exe stack:%s", ctx.Eip, where, stack );
	}

	EnterCriticalSection( &s_startupLock );
	if (s_startupLog) {
		fclose( s_startupLog );
		s_startupLog = nullptr;
	}
	LeaveCriticalSection( &s_startupLock );
	return 0;
}

static void StartStartupTimeline()
{
	QueryPerformanceFrequency( &s_startupFreq );
	QueryPerformanceCounter( &s_startupT0 );
	InitializeCriticalSection( &s_startupLock );
	if (fopen_s( &s_startupLog, WRAPPER_GL_SHORT_NAME_STRING "_startup.log", "w" ))
		s_startupLog = nullptr;
	if (!s_startupLog)
		return;
	SYSTEMTIME st;
	GetLocalTime( &st );
	fprintf( s_startupLog, "QindieGL startup timeline, DLL loaded at %02d:%02d:%02d.%03d (t = 0)\n",
			 st.wHour, st.wMinute, st.wSecond, st.wMilliseconds );
	// DllMain of a statically imported DLL runs on the main thread
	if (DuplicateHandle( GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_startupMainThread,
						 THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0 )) {
		HANDLE h = CreateThread( NULL, 0, StartupSamplerThread, NULL, 0, NULL );
		if (h) CloseHandle( h );
	}
}

//=========================================
// DLL Entry Point
//-----------------------------------------
// Init and shutdown global DLL data
//=========================================

BOOL APIENTRY DllMain( HANDLE, DWORD ul_reason_for_call, LPVOID )
{
    switch ( ul_reason_for_call )
	{
		case DLL_PROCESS_ATTACH:
			StartStartupTimeline();
			logInit();
			InstallCrashHandlers();
			g_hPatchDone = CreateEventA(NULL, TRUE, FALSE, NULL);
			StartKotorPatcher();
			HookGDI32PixelFormatFunctions();
			// Verify critical OPENGL32 IAT entries aren't NULL after hooking
			if (InMainImage(0x986238, 0x986354 + 4 - 0x986238) && InMainImage(0x9863B0, 4)) {
				HMODULE hExe = GetModuleHandle(NULL);
				// Check glCopyTexSubImage2D at IAT address 0x986354 (entry 71 in OPENGL32 imports)
				// Also check a few nearby entries
				DWORD_PTR *pIAT = (DWORD_PTR *)0x986354;
				DWORD oldProt;
				if (VirtualProtect(pIAT, 4, PAGE_READONLY, &oldProt)) {
					logPrintf("IAT Check: [0x986354] (glCopyTexSubImage2D) = %p\n", (void*)*pIAT);
					VirtualProtect(pIAT, 4, oldProt, &oldProt);
				}
				// Check first and last GL IAT entries too
				pIAT = (DWORD_PTR *)0x986238; // glLightfv (first)
				logPrintf("IAT Check: [0x986238] (glLightfv) = %p\n", (void*)*pIAT);
				pIAT = (DWORD_PTR *)0x9863B0; // glFogi (last)
				logPrintf("IAT Check: [0x9863B0] (glFogi) = %p\n", (void*)*pIAT);
			}
			// Set hardware write watchpoint on [0x986354] using DR0
			// This will fire EXCEPTION_SINGLE_STEP when anything writes to that IAT entry
			if (InMainImage(0x986354, 4)) {
				CONTEXT ctx = {};
				ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
				HANDLE hThread = GetCurrentThread();
				if (GetThreadContext(hThread, &ctx)) {
					ctx.Dr0 = 0x986354; // watch address
					// DR7: bit 0 = L0 (local enable DR0)
					// bits 16-17 = R/W0 = 01 (write only)
					// bits 18-19 = LEN0 = 11 (4 bytes)
					ctx.Dr7 = (ctx.Dr7 & ~(DWORD)0x000F0003) | 0x000D0001;
					ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
					if (SetThreadContext(hThread, &ctx))
						logPrintf("HW Watchpoint: DR0 set on [0x986354] (4-byte write)\n");
					else
						logPrintf("HW Watchpoint: SetThreadContext failed (err=%u)\n", GetLastError());
				} else {
					logPrintf("HW Watchpoint: GetThreadContext failed (err=%u)\n", GetLastError());
				}
			}
			// Hook ExitProcess to detect clean exits
			s_realExitProcess = (pfnExitProcess)GetProcAddress(GetModuleHandleA("kernel32.dll"), "ExitProcess");
			if (PatchIATEntry(GetModuleHandle(NULL), "kernel32.dll", "ExitProcess", (FARPROC)Hooked_ExitProcess))
				logPrintf("ExitProcess hook installed\n");
			D3DGlobal_Init( true );
			StartupMark( "DllMain done" );
			// Check if trace logging is enabled via registry
			{
				HKEY hKey;
				DWORD dwValue = 0, dwSize = sizeof(DWORD), dwType = REG_DWORD;
				if (RegOpenKeyEx(HKEY_CURRENT_USER, WRAPPER_REGISTRY_PATH "\\Settings", 0L, KEY_READ, &hKey) == ERROR_SUCCESS) {
					RegQueryValueEx(hKey, "TraceLog", nullptr, &dwType, (LPBYTE)&dwValue, &dwSize);
					RegCloseKey(hKey);
				}
				g_bTraceLog = (dwValue != 0);
				if (g_bTraceLog) {
					traceInit();
					logPrintf("Trace logging ENABLED\n");
				}
			}
			break;
		case DLL_PROCESS_DETACH:
			logPrintf("\n--- DLL_PROCESS_DETACH ---\n");
			tracePrintf("\n--- DLL_PROCESS_DETACH ---\n");
			traceShutdown();
			D3DGlobal_Cleanup( true );
			if (g_hPatchDone) { CloseHandle(g_hPatchDone); g_hPatchDone = NULL; }
			logShutdown();
			break;
		default:
			break;
    }
    return TRUE;
}
