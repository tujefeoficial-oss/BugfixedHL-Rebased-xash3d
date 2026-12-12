//
// Replacement for the parts of tier0.dll and vstdlib.dll that the client uses.
// Those DLLs ship with Steam Half-Life and are not present in Xash3D FWGS.
//
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <winlite.h>

#include <tier0/platform.h>
#include <tier0/dbg.h>
#include <tier0/fasttimer.h>
#include <tier0/threadtools.h>
#include <tier0/vcrmode.h>
#include <tier0/icommandline.h>
#include <vstdlib/random.h>

//-----------------------------------------------------------------------------
// Spew
//-----------------------------------------------------------------------------
namespace
{

SpewRetval_t DefaultSpew(SpewType_t, tchar const *pMsg)
{
	OutputDebugStringA(pMsg);
	return SPEW_CONTINUE;
}

SpewOutputFunc_t s_fnSpew = DefaultSpew;
SpewType_t s_SpewType = SPEW_MESSAGE;

SpewRetval_t Spew(SpewType_t type, const char *fmt, va_list args)
{
	char buf[4096];
	vsnprintf(buf, sizeof(buf), fmt, args);
	return s_fnSpew(type, buf);
}

}

void SpewOutputFunc(SpewOutputFunc_t func)
{
	s_fnSpew = func ? func : DefaultSpew;
}

SpewOutputFunc_t GetSpewOutputFunc()
{
	return s_fnSpew;
}

void Msg(tchar const *pMsg, ...)
{
	va_list args;
	va_start(args, pMsg);
	Spew(SPEW_MESSAGE, pMsg, args);
	va_end(args);
}

void Warning(tchar const *pMsg, ...)
{
	va_list args;
	va_start(args, pMsg);
	Spew(SPEW_WARNING, pMsg, args);
	va_end(args);
}

void Error(tchar const *pMsg, ...)
{
	char buf[4096];
	va_list args;
	va_start(args, pMsg);
	vsnprintf(buf, sizeof(buf), pMsg, args);
	va_end(args);

	s_fnSpew(SPEW_ERROR, buf);
	MessageBoxA(nullptr, buf, "Client Error", MB_OK | MB_ICONERROR);
	_exit(1);
}

//-----------------------------------------------------------------------------
// Asserts
//-----------------------------------------------------------------------------
void _SpewInfo(SpewType_t type, tchar const *, int)
{
	s_SpewType = type;
}

SpewRetval_t _SpewMessage(tchar const *pMsg, ...)
{
	va_list args;
	va_start(args, pMsg);
	SpewRetval_t ret = Spew(s_SpewType, pMsg, args);
	va_end(args);

	// A breakpoint without a debugger would crash the game
	if (ret == SPEW_DEBUGGER && !IsDebuggerPresent())
		ret = SPEW_CONTINUE;

	return ret;
}

void _ExitOnFatalAssert(tchar const *, int)
{
	_exit(1);
}

bool ShouldUseNewAssertDialog()
{
	return false;
}

bool DoNewAssertDialog(const tchar *, int, const tchar *)
{
	return false;
}

void _AssertValidReadPtr(void *, int) { }
void _AssertValidWritePtr(void *, int) { }
void AssertValidStringPtr(const tchar *, int) { }

//-----------------------------------------------------------------------------
// Platform
//-----------------------------------------------------------------------------
int64 g_ClockSpeed = 1000000000;

double Plat_FloatTime()
{
	static const auto start = std::chrono::steady_clock::now();
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

static const std::thread::id s_MainThread = std::this_thread::get_id();

bool ThreadInMainThread()
{
	return std::this_thread::get_id() == s_MainThread;
}

// Not defined as a function when platform.h turns it into a macro
#ifndef Plat_IsInDebugSession
bool Plat_IsInDebugSession()
{
	return IsDebuggerPresent() != 0;
}
#endif

// tier1 critical sections are entered through the VCR hooks. Nothing else is used.
namespace
{

void VCREnterCriticalSection(void *pCS)
{
	EnterCriticalSection(static_cast<CRITICAL_SECTION *>(pCS));
}

VCR_t MakeVCR()
{
	VCR_t vcr = {};
	vcr.Hook_EnterCriticalSection = VCREnterCriticalSection;
	return vcr;
}

VCR_t s_VCR = MakeVCR();

}

VCR_t *g_pVCR = &s_VCR;

//-----------------------------------------------------------------------------
// Random numbers
//-----------------------------------------------------------------------------
CUniformRandomStream::CUniformRandomStream()
    : m_idum(0)
    , m_iy(0)
    , m_iv()
{
}

void CUniformRandomStream::SetSeed(int iSeed)
{
	m_idum = iSeed;
}

float CUniformRandomStream::RandomFloat(float flMinVal, float flMaxVal)
{
	m_idum = static_cast<int>(static_cast<unsigned>(m_idum) * 214013u + 2531011u);
	float frac = static_cast<float>((static_cast<unsigned>(m_idum) >> 16) & 0x7FFF) / 32767.0f;
	return flMinVal + (flMaxVal - flMinVal) * frac;
}

int CUniformRandomStream::RandomInt(int iMinVal, int iMaxVal)
{
	if (iMaxVal <= iMinVal)
		return iMinVal;

	m_idum = static_cast<int>(static_cast<unsigned>(m_idum) * 214013u + 2531011u);
	unsigned range = static_cast<unsigned>(iMaxVal - iMinVal) + 1u;
	unsigned value = (static_cast<unsigned>(m_idum) >> 16) & 0x7FFF;
	return iMinVal + static_cast<int>(value % range);
}

CGaussianRandomStream::CGaussianRandomStream(IUniformRandomStream *pUniformStream)
{
	AttachToStream(pUniformStream);
}

void CGaussianRandomStream::AttachToStream(IUniformRandomStream *pUniformStream)
{
	m_pUniformStream = pUniformStream;
	m_bHaveValue = false;
	m_flRandomValue = 0.0f;
}

float CGaussianRandomStream::RandomFloat(float flMean, float flStdDev)
{
	float u1 = m_pUniformStream ? m_pUniformStream->RandomFloat(0.0f, 1.0f) : ::RandomFloat(0.0f, 1.0f);
	float u2 = m_pUniformStream ? m_pUniformStream->RandomFloat(0.0f, 1.0f) : ::RandomFloat(0.0f, 1.0f);

	if (u1 < 1e-6f)
		u1 = 1e-6f;

	return flMean + flStdDev * sqrtf(-2.0f * logf(u1)) * cosf(6.2831853f * u2);
}

float RandomFloat(float flMinVal, float flMaxVal)
{
	return flMinVal + (flMaxVal - flMinVal) * (static_cast<float>(rand()) / RAND_MAX);
}

//-----------------------------------------------------------------------------
// Command line (read-only view of the process command line)
//-----------------------------------------------------------------------------
namespace
{

class CStaticCommandLine : public ICommandLine
{
public:
	CStaticCommandLine() { CreateCmdLine(GetCommandLineA()); }

	void CreateCmdLine(const char *commandline) override
	{
		m_Line = commandline ? commandline : "";
		m_Args.clear();

		std::string arg;
		bool quoted = false;

		for (char c : m_Line)
		{
			if (c == '"')
				quoted = !quoted;
			else if ((c == ' ' || c == '\t') && !quoted)
			{
				if (!arg.empty())
					m_Args.push_back(arg);
				arg.clear();
			}
			else
				arg += c;
		}

		if (!arg.empty())
			m_Args.push_back(arg);
	}

	void CreateCmdLine(int argc, char **argv) override
	{
		m_Line.clear();
		m_Args.assign(argv, argv + argc);
	}

	const char *GetCmdLine() const override { return m_Line.c_str(); }

	const char *CheckParm(const char *psz, const char **ppszValue) const override
	{
		int i = FindParm(psz);

		if (ppszValue)
			*ppszValue = (i && i + 1 < ParmCount()) ? m_Args[i + 1].c_str() : nullptr;

		return i ? m_Args[i].c_str() : nullptr;
	}

	void RemoveParm(const char *) override { }
	void AppendParm(const char *, const char *) override { }

	const char *ParmValue(const char *psz, const char *pDefaultVal) const override
	{
		int i = FindParm(psz);
		return (i && i + 1 < ParmCount()) ? m_Args[i + 1].c_str() : pDefaultVal;
	}

	int ParmValue(const char *psz, int nDefaultVal) const override
	{
		const char *value = ParmValue(psz, static_cast<const char *>(nullptr));
		return value ? atoi(value) : nDefaultVal;
	}

	float ParmValue(const char *psz, float flDefaultVal) const override
	{
		const char *value = ParmValue(psz, static_cast<const char *>(nullptr));
		return value ? static_cast<float>(atof(value)) : flDefaultVal;
	}

	int ParmCount() const override { return static_cast<int>(m_Args.size()); }

	// Index 0 is the executable, so 0 also means "not found"
	int FindParm(const char *psz) const override
	{
		for (int i = 1; i < ParmCount(); i++)
		{
			if (!_stricmp(m_Args[i].c_str(), psz))
				return i;
		}

		return 0;
	}

	const char *GetParm(int nIndex) const override
	{
		return (nIndex >= 0 && nIndex < ParmCount()) ? m_Args[nIndex].c_str() : "";
	}

private:
	std::string m_Line;
	std::vector<std::string> m_Args;
};

}

ICommandLine *CommandLine()
{
	static CStaticCommandLine commandLine;
	return &commandLine;
}
