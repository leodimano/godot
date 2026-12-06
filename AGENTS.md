# Fork development rules

## Wild identity and versioning

- The fork is named **Wild**. Keep the upstream Godot version separate from the
  fork's independent semantic version.
- The first release is `Godot 4.7.2 — Wild v0.1.0`, with the Git tag
  `4.7.2-wild-v0.1.0`. A later release uses the same form. Create a tag or
  publish a release only when the owner asks for it. The build metadata does
  not contain the Wild version.
- The tag is a composite identifier; Wild's SemVer component is `0.1.0`.
  Preserve Godot's upstream version fields. Do not use build metadata as an
  ordered version or treat the fork label as a bytecode compatibility check.
- Editor and export templates still need matching bytecode compatibility
  identities. A matching display name alone does not establish compatibility.

## Upstream build parity

- Godot `4.7.2-stable` is the comparison baseline. Follow upstream C++ style,
  contribution guidelines, and the version-matched official release tooling.
- Use `godotengine/build-containers` and `godotengine/godot-build-scripts` for
  release toolchains, dependency versions, compiler options, and packaging.
  Pin the source and tooling commits; record container digests and resolved
  toolchain versions with validation evidence.
- A supported local compiler or an upstream CI job is not necessarily the
  official release setup. For Windows x86/x64, follow the release scripts'
  MinGW/GCC container build, not the automatically detected MSVC installation.
- Do not add unrelated engine workarounds to accommodate a different local
  toolchain. Check the same behavior with the official release setup first.
  Ask before deviating from its tools or build practices.
- Do not disable engine modules, renderers, or optimizations to get a build or
  test to pass. Keep build outputs separate by toolchain and architecture.
- Preserve earlier local test evidence, but do not present it as official-build
  qualification. Mark untested release configurations as pending.

## Working practices

- Use `main` as the active integration and publication branch for this solo
  project. Historical feature branches are not required to obtain the current
  implementation. Preserve upstream comparison tags and history.
- Run tests selected by the code change, not the entire game suite each time.
  Keep full logs on disk and report concise summaries or relevant failures.
- Do not open new terminal windows or tabs. Use internal/hidden processes and
  `--no-daemon` for Gradle.
- Make small cohesive commits with explanatory bodies. Do not add release tags,
  version bumps, or compatibility migrations for unreleased development work.
- Update `WILD_CHANGELOG.md` with each change that a user can see. Follow Keep
  a Changelog: put the line under `[Unreleased]`, in the group Added, Changed,
  Deprecated, Removed, Fixed or Security, then in the engine area. Write one
  full sentence for each change. Do not put test results, measurements or
  reasons there. Keep upstream `CHANGELOG.md` intact.
- Update `WILD_VALIDATION.md` with each completed engine capability. Record
  the date, related commits, cause, change, verified results and limits.
  Separate measured application outcomes from engine correctness checks; never
  turn pending validation into a result.
- Write both files in ASD-STE100 (Simplified Technical English).
