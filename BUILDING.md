# Building and testing

Use MSVC x64 C++ Build Tools and a Windows SDK. Run `build.cmd` from this directory. MinHook source and its license are included under `minhook/`.

The output is `build/ProfileConfigFix.dll`. Use 64-bit Python to run `python test_profile_fix.py` for 15 policy/file boundary checks. For the optional retail hash and instruction checks, install `pefile` and run:

```text
python test_profile_fix.py --engine "path/to/Titanfall2/bin/x64_retail/engine.dll"
```

The plugin uses the exact inspected retail engine build. It checks that hash again at runtime and leaves unsupported builds untouched. It does not patch the game DLL on disk.
