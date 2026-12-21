# CrossPoint Reader agent guide

This repository is a private fork of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), open-source e-reader firmware. The fork supports two builds:

- **X4 Pro, full build** (PlatformIO environment `x4pro`): the owner's own device (ESP32-S3, 16 MB flash, 8 MB PSRAM, touch). It is the main target. Flashcards, reading statistics, and every other fork feature are developed, built, and released for it.
- **X4 Classic, simple build** (`x4c-simple`, flag `CROSSPOINT_SIMPLE_UI`): a device for an older reader with little computer experience. Same ESP32-S3 board as the X4 Pro, but buttons only: no touch and no frontlight. Home shows the recent books, Library, "Download Books" (the configured OPDS servers), File Transfer (Wi-Fi and USB drive) and Settings; UI languages are English and German. The owner sets the device up. Keep this build simple: a new fork feature stays out of its Home menu unless the human asks for it there. CI and `release.yml` do not build it; its OTA image is built by hand (see [release.md](.agents/rules/release.md)).

Other board profiles come from upstream and only need to keep compiling as far as an upstream merge requires; do not spend design effort, flash budget arguments, or testing on them.

Upstream `develop` is merged into this fork regularly. Keep changes to upstream files small and local so those merges stay cheap; put fork features in their own files where that is practical.

## FreeInk SDK

The [FreeInk SDK](freeink-sdk/) supplies the board profiles, hardware drivers,
and shared UI components. Before adding an API or device-specific code, check
the firmware HAL and the SDK source at the revision pinned by this repository.
Use the [SDK documentation](freeink-sdk/docs/README.md) and
[FreeInk SDK index](https://freeink.org/llms.txt) to find the relevant contract.
Check `git submodule status`: a different local SDK revision must be accounted
for, not silently treated as the pinned firmware dependency.

## Start here

At session start, run `uname -s`, `git branch --show-current`, `git remote -v`, and `git status --short`. Work targets `develop`; `origin` is the fork and `upstream` is the upstream project.

Base claims on repository evidence: cite the paths and line numbers that justify a proposed change. Explain the mechanism behind performance or memory claims. For every fix, tell the human how to verify it.

First inspect the relevant code and current behavior to establish whether a change is needed, and check existing mechanisms before adding an API, setting, task, or persistent state.

Use the table to find guidance for the decisions being changed. Read relevant sections, not every file associated with a touched subsystem. The rules describe this fork and the X4 Pro. If a rule or skill contradicts this guide, this guide wins; correct the rule in the same change.

| Decision being changed | Relevant guidance |
| --- | --- |
| Routine builds or host setup | [existing environment](.agents/rules/environment.md#build-in-an-existing-environment) |
| Personal build flags or ports | [local overrides](.agents/rules/environment.md#platformiolocalini-personal-overrides) |
| Allocation size/failure, buffer or cache lifetime, hot-path containers, or device hardware | [hardware-resources.md](.agents/rules/hardware-resources.md); use `heap-discipline` for allocation decisions |
| Optional features in shared code, new struct fields or template code, device-specific code, or SDK bumps | [flash size](.agents/rules/hardware-resources.md#flash-size-unused-features-must-cost-nothing) |
| Hardware/storage access, rendering contracts, input ownership, or SDK boundaries | [HAL contracts](.agents/rules/architecture-hal.md#hardware-abstraction-layer-hal) and relevant sections of `hal-and-abstractions` |
| Build flags, dependencies, or board profiles | [build environment and flags](.agents/rules/architecture-hal.md#build-environment) |
| C or C++ implementation | [coding conventions](.agents/rules/coding-standards.md#naming-conventions); consult the relevant pitfall/allocation section and use `control-flow-clarity` for state modeling |
| Lists, controls, touch routing, or layout | [shared UI](.agents/rules/ui-activities.md#shared-ui-and-input) and [orientation](.agents/rules/ui-activities.md#orientation-aware-logic) |
| How a screen looks, or pictures of a design for the human | [UI preview](scripts/ui_preview/README.md): draws the real screens on the host |
| Input edges or activity/popup transitions | [input ownership](.agents/rules/ui-activities.md#input-frames-and-ownership) and its transition/verification sections |
| Activity resources or worker tasks | [activity lifecycle](.agents/rules/ui-activities.md#activity-lifecycle-and-memory-management) and [workers](.agents/rules/ui-activities.md#freertos-task-guidelines) |
| Runtime font discovery, rendering, or cache lifetime | [font ownership](.agents/rules/ui-activities.md#runtime-fonts-and-cache-ownership) |
| Plugin, service, web endpoint, or protected-book contracts | [service contracts](.agents/rules/architecture-hal.md#service-and-plugin-contracts) and the linked contract that applies |
| Builds, formatting, or verification | [testing workflow](.agents/rules/testing-debugging.md#testing-and-verification-workflow) and [compact build output](.agents/rules/testing-debugging.md#compact-build-output) |
| Crashes, CI, or serial measurements | [crash diagnosis](.agents/rules/testing-debugging.md#debugging-crashes) or the matching CI/serial section |
| Branch creation, merges, commits, or publication | [git-workflow.md](.agents/rules/git-workflow.md) |
| Version bumps, releases, or OTA updates | [release.md](.agents/rules/release.md) |
| User-facing strings or language metadata | [translation workflow](.agents/rules/generated-files-cache.md#translation-workflow) |
| Generated HTML/i18n or font assets | [generated sources](.agents/rules/generated-files-cache.md#files-generated-by-build-scripts) or [font generation](.agents/rules/generated-files-cache.md#font-generation) |
| Cache formats, layout persistence, or invalidation | [versioning](.agents/rules/generated-files-cache.md#cache-file-format-versioning) and [invalidation](.agents/rules/generated-files-cache.md#cache-invalidation-rules) |
| Restructuring, extraction, or separating unrelated cleanup | the `refactor-for-review` skill |

Repository-local skills live under `.agents/skills/`. Their descriptions identify specific procedures to use when needed; a keyword match alone does not require loading a skill.

## Working in this fork

The human decides what the fork contains; upstream's `SCOPE.md` does not limit it. Prefer the simplest design that meets the requirement and that its owner can understand and maintain.

Commit only when the human asks, and push only on an explicit instruction to push. Never open a pull request against upstream unless the human asks for it.

Repository-facing prose: use plain English and standard technical terms. Code comments must be short and useful after merge; follow the
[comment rules](.agents/rules/coding-standards.md#comment-style).

## Before calling firmware work done

For a change that can affect the firmware or its build: review your own diff, run `./bin/clang-format-fix -g`, run the host tests that cover the changed code, and build the `x4pro` environment. Also build `x4c-simple` when the change touches shared code it compiles (Home, library, OPDS, reader, settings, board or build configuration); nothing else builds it until an OTA image is needed. CI runs only when a push to `develop` carries a new version, so these local checks are the ones that count before a push. When the change alters a screen, draw it with `python3 scripts/ui_preview/preview.py`, look at the result in portrait, landscape and `--buttons`, and show the pictures to the human; add the screen to the preview if it is missing. Report each check that ran and each that did not, with the reason. The [firmware-handoff](.agents/skills/firmware-handoff/SKILL.md) review with independent reviewers is for changes the human asks to have reviewed that way. Testing on the device is the human's part.
