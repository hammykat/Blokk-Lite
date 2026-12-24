# Building BlokkLite for Android

BlokkLite is pure SDL2 + stb_image + miniaudio, which is exactly what SDL's own Android project template expects,
so no Blokk-specific Android plumbing is needed beyond the CMake already in this repo.

## One-time setup

1. Install Android Studio, an NDK (r26+) and CMake through its SDK Manager.
2. Get SDL's Android project skeleton (the Java `Activity`, `AndroidManifest.xml`, Gradle scripts):
   it ships inside the SDL repo at `android-project/`. Since `vendor/SDL` is already a submodule of this repo,
   you already have it:
   ```
   cp -r vendor/SDL/android-project android
   ```
3. Inside `android/app/jni/src`, delete the sample `SDL_main.c` and instead point Gradle's CMake build at this
   repo's root `CMakeLists.txt` (see `android/app/build.gradle`'s `externalNativeBuild` block — set `path` to
   `../../../../CMakeLists.txt` relative to `android/app`).
4. In `android/app/build.gradle`, set:
   ```gradle
   externalNativeBuild {
       cmake {
           arguments "-DBLOKK_BUILD_EXAMPLES=OFF", "-DANDROID_STL=c++_shared"
           abiFilters 'arm64-v8a' // add 'armeabi-v7a' or 'x86_64' if you need them
       }
   }
   ```
5. Your game's own `.cpp` files go in a library target that links `BlokkLite`; `AndroidManifest.xml`'s
   `<meta-data android:name="android.app.lib_name" android:value="yourgame" />` must match that target's name
   (CMake builds it as `libyourgame.so`, loaded by SDL's `SDLActivity`).

## What already works without changes

* **CMake**: `BlokkLite` builds as a `SHARED` library on Android automatically (`if (ANDROID)` in the root
  `CMakeLists.txt`), because SDL's Java `Activity` loads exactly one `.so`. `SDL2::SDL2main` and `log` are linked
  in for you.
* **SIMD**: `arm64-v8a` always has NEON, so the engine's physics kernels run the `neon64` table with zero
  configuration — there is no equivalent of x86's "which AVX level is this CPU" problem on Android.
* **Logging**: `Engine`'s logger writes to Android's `logcat` instead of a file (see `src/Handling.cpp`,
  `#ifdef __ANDROID__`), since an APK's working directory isn't writable.
* **Entry point**: `main()` is left alone on Android (see `src/SdlInclude.hpp`) so SDL's Java side can rename it to
  `SDL_main` and call it from `SDLActivity`, the way every other SDL2 Android game works.
* **Fullscreen**: `Engine`'s window always opens fullscreen and non-resizable on Android (there is no windowed mode
  on a phone), regardless of what you pass in `EngineConfig`.
* **Touch input**: `Engine::GetTouches()` returns every finger currently on the screen, in view pixels (same space
  as `GetMousePosition()`), including on desktop if the device has a touchscreen.
* **Assets**: load everything (`CreateAnimation`, `LoadSound`, `AddTileLayer`, ...) with a path relative to the
  APK's assets, e.g. `"sprites/player.png"` for a file placed in `android/app/src/main/assets/sprites/player.png`.
  Reading goes through SDL's `SDL_RWops` (`src/FileIO.hpp`), which already knows how to read out of an APK, so no
  extra code is needed in your game.

## What you still have to do yourself

* Package your game's own assets into `android/app/src/main/assets/`.
* An app icon, `versionCode`/`versionName`, and anything else Google Play requires — that's all in
  `android/app/src/main/AndroidManifest.xml` and `build.gradle`, same as any Android app.
* The editor (`BLOKK_BUILD_EDITOR`) is desktop-only (ImGui's SDL2 backend assumes a desktop input/windowing model)
  and is skipped automatically when `ANDROID` is set.

## Testing without a phone

An Android emulator (x86_64 system image) runs the same `BlokkLite.so`; CMake then picks the `sse2`/`sse4_1`/`avx`/
`avx2` SIMD path instead of `neon64`, chosen the same way as on a desktop x86 CPU (`src/Simd/SimdDispatch.cpp`).
