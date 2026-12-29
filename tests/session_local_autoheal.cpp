#include <cstdlib>

#define WCG_MONITOR_WAIT_TEST
#include "../src/main.cpp"

static void check(bool result, const char* message) {
    if (result) return;
    std::cerr << message << '\n';
    std::exit(1);
}

static ProcSample compositor(DWORD sessionId, uint32_t pid, uint64_t created,
                             uint32_t tid, int64_t cpuTime) {
    ProcSample process{};
    process.pid = pid;
    process.sessionId = sessionId;
    process.creationTime = created;
    process.lowerName = L"dwm.exe";
    ThreadSample thread{};
    thread.tid = tid;
    thread.creationTime = created + 1;
    thread.totalTime100ns = cpuTime;
    process.threads.emplace(tid, thread);
    return process;
}

static void test_selection_and_cpu() {
    const ProcessSamples before{
        {100, compositor(1, 100, 1000, 101, 100)},
        {200, compositor(2, 200, 2000, 201, 100)}
    };
    auto after = before;
    after.at(100).threads.at(101).totalTime100ns += 9000000;
    after.at(200).threads.at(201).totalTime100ns += 10000000;
    const auto* local = find_local_dwm(after, 1);
    check(local && local->pid == 100, "Select the DWM in the guard's session");
    check(!find_local_dwm(after, 0) && !find_local_dwm(after, 3),
          "Reject session 0 or a missing local compositor");

    const auto cpu = sample_dwm_cpu(find_local_dwm(before, 1), local, 1.0);
    check(cpu.hotThread == DwmThread{{1, 100, 1000}, 101, 1001} && cpu.hotThreadPct == 90.0,
          "The hotter thread in another session must never contribute to recovery");

    auto replacement = *local;
    ++replacement.creationTime;
    check(!sample_dwm_cpu(find_local_dwm(before, 1), &replacement, 1.0).hotThread.tid,
          "Reject a reused PID");
    replacement = *local;
    ++replacement.threads.at(101).creationTime;
    check(!sample_dwm_cpu(find_local_dwm(before, 1), &replacement, 1.0).hotThread.tid,
          "Reject a reused TID");

    after.emplace(300, compositor(1, 300, 3000, 301, 100));
    check(!find_local_dwm(after, 1), "Reject ambiguous same-session compositors");
}

static void test_elapsed_time() {
    const DwmThread thread{{1, 100, 1000}, 101, 1001};
    for (double interval : {250.0, 1000.0, 3000.0}) {
        DwmStall stall;
        for (double t = 0.0; t <= 12000.0; t += interval) {
            const double end = t + 200.0;
            check(stall.observe(thread, true, t, end, end, 12.0) == (t == 12000.0),
                  "Require the duration at every probe cadence");
        }
    }

    DwmStall stall;
    check(!stall.observe(thread, true, 0, 200, 200, 0.1), "One long probe cannot trigger recovery");
    check(!stall.observe(thread, true, 0, 200, 400, 0.1), "A cached probe cannot trigger recovery");
    check(stall.observe(thread, true, 1100, 1300, 1300, 0.1), "Honor a non-default duration");
}

static void test_resets() {
    const DwmThread thread{{1, 100, 1000}, 101, 1001};
    for (const auto& changedThread : {DwmThread{},
            DwmThread{{2, 100, 1000}, 101, 1001},
            DwmThread{{1, 100, 2000}, 101, 1001},
            DwmThread{{1, 100, 1000}, 102, 1001},
            DwmThread{{1, 100, 1000}, 101, 2001}}) {
        DwmStall stall;
        stall.observe(thread, true, 0, 200, 200, 3.0);
        stall.observe(thread, true, 1500, 1700, 1700, 3.0);
        check(!stall.observe(changedThread, true, 3000, 3200, 3200, 3.0),
              "Uncertainty or an identity change discards accumulated evidence");
    }

    DwmStall stall;
    stall.observe(thread, true, 0, 200, 200, 3.0);
    stall.observe(thread, false, 1500, 1700, 1700, 3.0);
    check(!stall.observe(thread, true, 3000, 3200, 3200, 3.0),
          "One healthy probe clears the streak");
    check(!stall.observe(thread, true, 6100, 6300, 11000, 3.0), "Reject stale data");
    check(!stall.observe(thread, true, 11000, 11200, 11200, 3.0), "Stale data clears the streak");
    check(!stall.observe(thread, true, 16000, 16200, 16200, 3.0), "A probe gap clears the streak");
    check(stall.observe(thread, true, 19000, 19200, 19200, 3.0),
          "A fresh streak can reach the duration after a gap");
}

static void test_handle_validation() {
    const auto pid = GetCurrentProcessId();
    DWORD sessionId = 0;
    FILETIME created{}, exited{}, kernel{}, user{};
    check(ProcessIdToSessionId(pid, &sessionId) &&
          GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user),
          "Read the stand-in process identity");
    DwmProcess process{sessionId, pid, filetime_ticks(created)};
    check(!matches_dwm_process(GetCurrentProcess(), process),
          "Reject a process whose image is not the Windows compositor");

    if (sessionId) {
        const auto image = get_self_exe_path();
        check(matches_dwm_process(GetCurrentProcess(), process, image), "Accept matching test identity");
        auto stale = process;
        ++stale.creationTime;
        check(!matches_dwm_process(GetCurrentProcess(), stale, image), "Reject a reused PID");
        stale = process;
        ++stale.sessionId;
        check(!matches_dwm_process(GetCurrentProcess(), stale, image), "Reject another session");
    }
    check(GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user) != FALSE,
          "Read the stand-in thread creation time");
    DwmThread thread{process, GetCurrentThreadId(), filetime_ticks(created)};
    check(matches_dwm_thread(GetCurrentThread(), thread), "Validate the exact thread instance");
    ++thread.creationTime;
    check(!matches_dwm_thread(GetCurrentThread(), thread), "Reject a different thread instance");
    --thread.creationTime;
    ++thread.process.pid;
    check(!matches_dwm_thread(GetCurrentThread(), thread), "Reject a thread with the wrong owner");
}

// The direct reader must see the same threads as the system-wide scan it replaces.
static void test_direct_thread_reader() {
    UniqueHandle release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    check(!!release, "Create the thread release event");
    std::vector<std::thread> parked;
    for (int i = 0; i < 4; ++i) {
        parked.emplace_back([&] { WaitForSingleObject(release.get(), INFINITE); });
    }
    ThreadSamples direct;
    const bool complete = DwmThreadReader::read_threads(GetCurrentProcess(), direct);
    const auto processes = NtScanner{}.snapshot();
    SetEvent(release.get());
    for (auto& thread : parked) thread.join();

    check(complete && direct.size() >= 5, "Read every thread of a process directly");
    const auto& scanned = processes.at(GetCurrentProcessId()).threads;
    for (const auto& [tid, thread] : direct) {
        const auto match = scanned.find(tid);
        check(match != scanned.end() && match->second.creationTime == thread.creationTime &&
              match->second.totalTime100ns >= thread.totalTime100ns,
              "The direct reader and the system scan disagree about a thread");
    }
    check(!DwmThreadReader::read_threads(nullptr, direct) && direct.size() == 0,
          "An unreadable process must not look like one without threads");
}

static void test_sampling_window() {
    const double hz = 240.0, frame = 1000.0 / hz;
    check(dwm_window_is_healthy(24, 24 * frame, frame, hz), "A steady window at full rate may end early");
    check(!dwm_window_is_healthy(23, 23 * frame, frame, hz), "Less than 100 ms of frames is not enough");
    check(!dwm_window_is_healthy(24, 24 * frame / 0.78, frame / 0.78, hz), "A degraded rate needs the full window");
    check(!dwm_window_is_healthy(60, 63 * frame, 4 * frame, hz), "One long frame needs the full window");
    check(!dwm_window_is_healthy(8, 8 * 1000.0 / 60.0, 1000.0 / 60.0, 60.0), "Too few frames at 60 Hz");
    check(!dwm_window_is_healthy(24, 24 * frame, frame, 0.0), "An unknown clock is never healthy");
}

// The probe only pays for DWM's CPU use while observe_dwm would accept the result.
static void test_recovery_watch() {
    GuardConfig cfg;
    cfg.dwmHealSeconds = 600.0; // evidence may build up, but nothing here can restart the real DWM
    StabilityEngine engine(cfg, CpuTopology{}, true);
    check(engine.recovery_watch(1.0).enabled && !engine.recovery_watch(1.0).suspicious, "Watch by default");

    CompositorStats slow{};
    slow.valid = true;
    slow.dwmHz = 60.0;
    slow.dwmTargetHz = 240.0;
    const DwmCpu busy{DwmThread{{1, 100, 1000}, 101, 1001}, 90.0, 90.0};
    double now = qpc_now_ms();
    engine.observe_dwm(busy, slow, now - 10.0, now);
    check(engine.recovery_watch(now).suspicious, "A bad probe keeps the following windows at full length");
    auto good = slow;
    good.dwmHz = 240.0;
    now = qpc_now_ms();
    engine.observe_dwm({}, good, now - 1.0, now);
    check(!engine.recovery_watch(now).suspicious, "A healthy probe ends the suspicion");

    cfg.autoHealDwm = false;
    check(!engine.recovery_watch(1.0).enabled, "auto_heal_dwm = 0 needs no CPU readings");
    cfg.autoHealDwm = true;
    cfg.autoHealMode = AutoHealMode::Off;
    check(!engine.recovery_watch(1.0).enabled, "auto_heal_mode = off needs no CPU readings");
    cfg.autoHealMode = AutoHealMode::Countdown;
    cfg.paused.store(true);
    check(!engine.recovery_watch(1.0).enabled, "A paused guard needs no CPU readings");
}

static void test_monitor_stops_promptly() {
    CompositorMonitor monitor;
    monitor.start(/*lowOverhead=*/true);
    check(monitor.wait_for_pause(), "Monitor did not reach its inter-probe pause");
    const double begin = qpc_now_ms();
    monitor.stop();
    check(qpc_now_ms() - begin < 1000.0, "Stopping must not wait for the pause between probes");
}

static void test_heal_backoff() {
    const double minute = 60000.0;
    const double base = minute;
    HealBackoff backoff;
    check(backoff.on_heal(0.0, base) == base && backoff.level() == 0,
          "The first heal uses the base cooldown");
    check(backoff.on_heal(3 * minute, base) == 2 * base && backoff.level() == 1,
          "A relapse soon after a heal doubles the cooldown");
    check(backoff.on_heal(8 * minute, base) == 4 * base && backoff.level() == 2,
          "Each further relapse doubles it again");
    const double quietUntil = 8 * minute + 4 * base + HealBackoff::RELAPSE_WINDOW_MS;
    check(backoff.on_heal(quietUntil, base) == base && backoff.level() == 0,
          "A long healthy stretch returns to the base cooldown");

    double now = quietUntil;
    double cooldown = base;
    for (int i = 0; i < 12; ++i) {
        now += cooldown + minute;
        cooldown = backoff.on_heal(now, base);
    }
    check(backoff.level() == HealBackoff::MAX_LEVEL && cooldown == base * (1 << HealBackoff::MAX_LEVEL),
          "The cooldown is capped");
}

int main() {
    for (double hz : {20.0, 23.976, 24.0, 25.0, 29.97, 30.0, 60.0, 144.0, 240.0})
        check(composition_target(hz, 60, 120) == hz, "Prefer a valid composition clock");
    check(composition_target(0, 24, 60) == 24 && composition_target(1001, 0, 25) == 25 &&
          composition_target(19, 0, 0) == 0, "Validate fallback clocks");
    test_heal_backoff();
    test_selection_and_cpu();
    test_elapsed_time();
    test_resets();
    test_handle_validation();
    test_direct_thread_reader();
    test_sampling_window();
    test_recovery_watch();
    test_monitor_stops_promptly();
}
