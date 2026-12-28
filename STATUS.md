# WinCompositorGuard fork work — 2026-12-29

Use Softhe/WinCompositorGuard as the destination for any future branches and PRs. Upstream PRs 10–14 were closed without merging. The fork already contains the original five branches. No new work has been pushed.

## Stop before tests

The owner requested a model switch before any builds, checks, benchmarks or launches. All new integration work is untested. Earlier benchmark results apply only to the original heads.

- softhe/guard-stable at f20473c combines monitor, tray and update changes with journal retry and deferred DWM confirmation. The name is a candidate designation only. Review PowerShell 5.1 session registration and 7.0–7.3 body timeouts. Review the merged config test file and add fault injection for journal failures and late DWM recovery.
- softhe/scheduling-experiment builds on that candidate. 0343ba5 allows WCG_RELIEF_PERCENT=0 to isolate inheritance handling, with 25 as an unmeasured experimental default. 61595fa adds first-observation handling. 53e1c20 adds initial daemon protection. No 100 ms polling or incremental journal writes. Revisit the original README figures before publication.
- softhe/thread-index at 7dfbc80 is separate on 1928af2. The 64-thread crossover needs measurement. Keep separate until evaluated.
- t3/perf-hunt-10x-runtime-wins at ba9ab26 is an intermediate integration snapshot, not the current candidate.

Next when authorized, review the new source, add regression coverage, build and run isolated suites, then compare scheduling budgets and foreground delays. Keep actual DWM recovery and Explorer disruption off the owner's desktop. Do not treat synthetic measurements as real desktop results.
