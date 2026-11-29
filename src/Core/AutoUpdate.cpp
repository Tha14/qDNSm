#include "AutoUpdate.hpp"

#include "Hooks.hpp"
#include "MemoryWarning.hpp"
#include "NetUpdate.hpp"
#include "Utils/FileSystem.hpp"
#include "Utils/Timers.hpp"

#include <sys/ppu_thread.h>
#include <sys/sys_time.h>

static const char* const kStateFileName = "qDNSm-auto-update.ini";
static const uint64_t kDecisionDelayMs = 15000;

static volatile int s_IntervalDays = 0;
static volatile int s_Stop = 0;
static volatile int s_StateLock = 0;
static sys_ppu_thread_t s_ThreadId = SYS_PPU_THREAD_ID_INVALID;

static std::string StatePath()
{
	return GetCurrentDir() + kStateFileName;
}

static void LockState()
{
	while (__sync_lock_test_and_set(&s_StateLock, 1))
		sys_ppu_thread_yield();
}

static void UnlockState()
{
	__sync_lock_release(&s_StateLock);
}

static bool GetRtcSeconds(int64_t& seconds)
{
	sys_time_sec_t sec = 0;
	sys_time_nsec_t nsec = 0;

	if (sys_time_get_current_time(&sec, &nsec) != 0)
		return false;

	if (!AutoUpdate_IsRtcPlausible(sec))
		return false;

	seconds = static_cast<int64_t>(sec);
	return true;
}

static bool LoadState(AutoUpdateState& state)
{
	std::string content;

	if (!ReadFileText(StatePath(), content, 1024))
	{
		state = AutoUpdateState{};
		return false;
	}

	if (!AutoUpdate_ParseState(content, state))
		state = AutoUpdateState{};

	return true;
}

static bool SaveState(const AutoUpdateState& state)
{
	std::string content;
	AutoUpdate_SerializeState(state, content);
	return SaveFile(StatePath(), content.data(), content.size());
}

static void UpdateStartupState()
{
	if (s_IntervalDays <= 0)
		return;

	int64_t now = 0;
	const bool rtcValid = GetRtcSeconds(now);
	AutoUpdateState state{};

	LockState();
	LoadState(state);

	if (rtcValid)
	{
		if (state.loadsSinceAttempt != 0)
		{
			state.loadsSinceAttempt = 0;
			SaveState(state);
		}
	}
	else if (state.loadsSinceAttempt < 0xFFFFFFFFUL)
	{
		state.loadsSinceAttempt++;
		SaveState(state);
	}

	UnlockState();
}

static void AutoUpdateThread(uint64_t)
{
	UpdateStartupState();

	const uint64_t start = GetTimeNow();

	while (!s_Stop && ((GetTimeNow() - start) < kDecisionDelayMs))
		Sleep(100);

	if (s_Stop)
		sys_ppu_thread_exit(0);

	const int days = AutoUpdate_NormalizeInterval(s_IntervalDays);

	if ((days <= 0) || IsGameRunning() ||
		(GetMemoryWarningLevel() != MemoryWarningLevel::None))
	{
		sys_ppu_thread_exit(0);
	}

	int64_t now = 0;
	const bool rtcValid = GetRtcSeconds(now);
	AutoUpdateState state{};
	bool due = false;

	LockState();
	LoadState(state);
	due = AutoUpdate_IsDue(rtcValid, now, days, state);
	UnlockState();

	if (due && StartNetUpdate(true) && IsGameRunning())
		CancelNetUpdate();

	sys_ppu_thread_exit(0);
}

void AutoUpdate_Start()
{
	if (s_ThreadId != SYS_PPU_THREAD_ID_INVALID)
		return;

	s_Stop = 0;
	__sync_synchronize();

	const int result = sys_ppu_thread_create(
		&s_ThreadId,
		AutoUpdateThread,
		0,
		1059,
		0x8000,
		SYS_PPU_THREAD_CREATE_JOINABLE,
		"qDNSmAutoUpdate");

	if (result != 0)
		s_ThreadId = SYS_PPU_THREAD_ID_INVALID;
}

void AutoUpdate_Stop()
{
	s_Stop = 1;
	__sync_synchronize();

	if (s_ThreadId == SYS_PPU_THREAD_ID_INVALID)
		return;

	uint64_t exitCode = 0;

	if (sys_ppu_thread_join(s_ThreadId, &exitCode) == 0)
		s_ThreadId = SYS_PPU_THREAD_ID_INVALID;
}

void AutoUpdate_SetInterval(int days)
{
	s_IntervalDays = AutoUpdate_NormalizeInterval(days);
	__sync_synchronize();
}

bool AutoUpdate_ResetBaseline()
{
	int64_t now = 0;
	const bool rtcValid = GetRtcSeconds(now);
	AutoUpdateState state{};

	if (rtcValid)
	{
		state.lastAttemptTime = now;
		state.loadsSinceAttempt = 0;
	}

	LockState();
	const bool saved = SaveState(state);
	UnlockState();
	return saved;
}

void AutoUpdate_RecordAttempt()
{
	if (s_IntervalDays <= 0)
		return;

	int64_t now = 0;
	const bool rtcValid = GetRtcSeconds(now);
	AutoUpdateState state{};

	if (rtcValid)
	{
		state.lastAttemptTime = now;
		state.loadsSinceAttempt = 0;
	}

	LockState();
	SaveState(state);
	UnlockState();
}
