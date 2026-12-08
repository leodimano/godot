# Wild changelog

This file lists the changes of Wild in relation to Godot 4.7.2-stable
(`ed1daf0bf001b61586d9930840f2f1394092c079`). The changes of Godot are in the
upstream [changelog](CHANGELOG.md). That file stays unchanged.

The structure follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
The language follows ASD-STE100 (Simplified Technical English). Wild versions
follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html). The version
of Godot is a different number and stays unchanged. The label of a release is
`Godot <Godot version> — Wild v<Wild version>`.

Test results, measurements and limits are not in this file. They are in the
[Wild validation record](WILD_VALIDATION.md).

## Terms

| Term | Meaning |
|---|---|
| Precompiled export | An export that contains VM code and no GDScript source. |
| Template | The engine binary that an exported application uses. |

## [Unreleased]

### Fixed

#### GDScript

- A precompiled export now supports scripts that use the global name of an autoload.
- A precompiled export now runs a script's static initializer when the game first loads the script, as it does from source.
- If a precompiled script fails to load, the loader can still load independent scripts.
- A source reload can no longer replace a script in a precompiled bundle.

### Compatibility

- Make precompiled exports from Wild v0.1.0 again with the new editor and matching templates.

## [0.1.0] - 2026-12-06

Label: `Godot 4.7.2 — Wild v0.1.0`.

### Added

#### GDScript

- An export can contain VM code and no GDScript source. The export option is
  `script_export_mode`. The compression can be none or Zstandard.
- A precompiled export can run on a different operating system and a different
  pointer size than the computer that made it.
- The remote debugger operates with a precompiled export. Breakpoints, steps,
  file paths, line numbers and local variables are available.

#### Build system

- The build option `gdscript_compiler=no` makes a template without the
  GDScript source compiler. Such a template runs only precompiled exports.

#### Extensions

- The command `--dump-extension-api-to` writes the exact extension interface
  of the binary that runs it. The command is available in editors and in Debug
  templates.

#### Android

- The export option `gradle_build/minification` makes the Java and Kotlin code
  of a Release export smaller with R8. The default is off.
- A Release export with `gradle_build/minification` also removes the Android
  resources that the code does not use.

### Changed

#### Android

- The build tools are Gradle 9.8.0, Android Gradle Plugin 9.4.1 and R8 9.4.24.
  Before: Gradle 8.11.1, Android Gradle Plugin 8.6.1 and R8 8.6.27. The Java
  bytecode version stays 17.
- An Android package stores `.gdbc` files without ZIP compression.

#### Web

- The loader gives the fetched engine file to the browser unchanged. Thus the
  browser can keep the compiled engine code between visits.

### Fixed

#### GDScript

- A function with static types can use `await` on a call to an asynchronous
  function of a subclass. Before, a later integer operation in that function
  could fail.

#### Android

- The export finds a native library with a path that is relative to the
  project.

### Compatibility

- To use a precompiled export, the editor and the template must be from the
  same Wild build. A name that is equal is not sufficient.

[Unreleased]: https://github.com/leodimano/godot/compare/4.7.2-wild-v0.1.0...main
[0.1.0]: https://github.com/leodimano/godot/compare/4.7.2-stable...4.7.2-wild-v0.1.0
