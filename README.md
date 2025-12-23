# oggvorbisstr-to-wav

Fast converter for Godot `*.oggvorbisstr` resources (AudioStreamOggVorbis) to WAV.
It parses the embedded `OggPacketSequence` and decodes with libvorbis, without
running Godot.

## Requirements

- CMake 3.11+ (3.5+ required to build bundled libogg/libvorbis)
- C++17 compiler
- libogg + libvorbis (bundled by default, or system-installed)

## Build

By default this project fetches libogg/libvorbis via CMake FetchContent.

```
cmake -S . -B build
cmake --build build --config Release
```

To use system-installed libogg/libvorbis (vcpkg, system packages, etc.):

```
cmake -S . -B build -DOGGVORBISSTR_USE_THIRDPARTY=OFF
cmake --build build --config Release
```

### Windows + vcpkg example

```
vcpkg install ogg vorbis
cmake -S . -B build ^
  -DCMAKE_TOOLCHAIN_FILE=C:/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake ^
  -DOGGVORBISSTR_USE_THIRDPARTY=OFF
cmake --build build --config Release
```

## Usage

```
oggvorbisstr-to-wav <input.oggvorbisstr> <output.wav>
```

## Releases

Prebuilt executables are attached to GitHub Releases (Tags) under Assets for Windows and Linux. If you want a single-file download, grab the platform binary.

## Notes

- `*.oggvorbisstr` files are Godot resource files (RSRC), not standard .ogg files.
- If you vendor libogg/libvorbis sources under `thirdparty/ogg` and
  `thirdparty/vorbis`, FetchContent will use those local copies.

## License

MIT. Third-party libraries (libogg/libvorbis) are under their own licenses.
