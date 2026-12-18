# Über Engine

A shared rhythm engine, ported from Übernome's web engine to C++17, and the VST3 plug-ins built on it: Übernome (the metronome), the sequencer, Übergate (a trance gate) and Übertap (a tap delay). Built directly on the Steinberg VST3 SDK, with no other dependencies.

Status: **M0 in progress.** The repository, the SDK submodule, the CMake skeleton, the test runner, two empty scaffolding plug-ins and the reference export are in. The host-probe plug-in comes next. No engine code exists yet. The plan is in [docs/PLAN.md](docs/PLAN.md) (revision 6, approved), the feasibility study in [docs/FEASIBILITY.md](docs/FEASIBILITY.md) and the brief in [Resources/Ubernome_Engine_Design.md](Resources/Ubernome_Engine_Design.md).

## Requirements (macOS)

- macOS 11 or later. The build is a universal binary (Intel and Apple Silicon).
- Apple Command Line Tools (`xcode-select --install`). Full Xcode isn't needed.
- CMake 3.25 or later and Ninja. On this Intel Mac they are the official universal releases: `/Applications/CMake.app`, linked into `/usr/local/bin`, and `/usr/local/bin/ninja`.

## Build

```sh
git submodule update --init --recursive
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Each plug-in build:

- writes `build/VST3/Release/<Target>.vst3`
- ad-hoc signs it
- runs the Steinberg validator on it (also the ctest `vst3-validator-<Target>`)
- symlinks it into `~/Library/Audio/Plug-Ins/VST3/`, where Cubase finds it after a rescan

In a worktree, configure with `-DSMTG_CREATE_PLUGIN_LINK=OFF`, so that the links keep pointing at the main checkout (AGENTS.md).

The tests today are `ids-tests` (every class FUID is distinct and none is Übersub's) and the two validator runs.

## Plug-ins built

The plan names the products, not the M0 plug-ins. These are scaffolding with temporary names, and they are removed or replaced when the first product target is built.

| Target and bundle | Class display name | Category | Bundle identifier | Source folder |
|---|---|---|---|---|
| `UberEmptyInstrument` → `build/VST3/Release/UberEmptyInstrument.vst3` | Über Empty Instrument | `Instrument` | `com.reubendurham.uber-empty-instrument` | `products/empty_instrument/` |
| `UberEmptyEffect` → `build/VST3/Release/UberEmptyEffect.vst3` | Über Empty Effect | `Fx` | `com.reubendurham.uber-empty-effect` | `products/empty_effect/` |

Both are linked as `~/Library/Audio/Plug-Ins/VST3/<Target>.vst3`. The instrument has a stereo output and a MIDI input, and writes silence. The effect has a stereo input and output and a MIDI input, and passes its input through. Neither has parameters or saved state.

## VST3 SDK

`external/vst3sdk/` is a submodule pinned to the tag `v3.8.1_build_84`, commit `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96` (checked upstream with `git ls-remote`; the tag is lightweight). Übersub pins the same commit. Its `git submodule status` shows `v3.7.3_build_20-19-g3cdf9ca` only because `git describe` without `--tags` ignores lightweight tags; `git describe --tags` gives `v3.8.1_build_84`.

## Reference export

```sh
bash tools/reference/export.sh
```

Writes `reference/ubernome-known-good/` (git-ignored, never edited) from Übernome's tag `known-good-2026-12-15` (commit `bad05e19176ba8378967c0222e2be03b71e23691`): `public/js/lib`, `public/presets`, `public/fonts`, `test`, `docs` and `Resources/ubernome-polytempo-spec-v1.md` (PLAN §14.1). `reference/SOURCE` records the tag and commit. The script refuses to run when the tag is missing or points elsewhere, and leaves the previous export in place. It only reads Übernome. `UBERNOME_REPO` overrides the repository path.

## Layout

| Path | Contents |
|---|---|
| `CMakeLists.txt` | The one build: SDK, `uber_add_vst3`, the plug-ins and the tests |
| `products/empty_instrument/`, `products/empty_effect/` | M0 scaffolding plug-ins: IDs, version, processor, controller, factory |
| `resource/Info.plist.in` | Bundle Info.plist template (display name filled per target) |
| `tests/` | The minimal runner (`test.h`, `test_main.cpp`) and `plugins/test_ids.cpp`, run by `ctest` |
| `tools/reference/` | `export.sh`, the frozen reference export |
| `external/vst3sdk/` | Steinberg VST3 SDK submodule, pinned to `v3.8.1_build_84` |
| `docs/` | Plan and feasibility study |
| `Resources/` | Brief (read only) |
| `.agents/tasks/plan/`, `.agents/tasks/plan-r6/` | The planning record PLAN.md cites |
| `reference/` | Git-ignored frozen Übernome export |

## Licence

The VST3 SDK is MIT licensed. VST is a trademark of Steinberg Media Technologies GmbH. "VST" is not used in the product names.
