# SA-MP Android Client & Launcher — Community Source

Android launcher and native client source snapshot for independent development. The native build targets both ARM32 (`armeabi-v7a`) and ARM64 (`arm64-v8a`). This repository does **not** contain the original operator's release-signing credentials or Firebase configuration.

## Screenshots — GloryRP

### In-game HUDs

| Glory HUD | Classic HUD |
| :---: | :---: |
| ![Glory HUD](docs/screenshots/glory-hud.webp) | ![Classic HUD](docs/screenshots/classic-hud.webp) |

### Launcher interface

| Home | Server menu | Loading screen |
| :---: | :---: | :---: |
| ![GloryRP launcher home](docs/screenshots/glory-launcher-home.webp) | ![GloryRP launcher menu](docs/screenshots/glory-launcher-menu.webp) | ![GloryRP loading screen](docs/screenshots/glory-launcher-loading.webp) |

## 1. Install the exact build toolchain

| Component | Version / requirement |
| --- | --- |
| Java Development Kit | JDK 17 |
| Android Gradle Plugin | 8.2.1 (declared by the project) |
| Gradle | 8.9 (included wrapper; do not install another version manually) |
| Android SDK | Android 14 / API 34 |
| Android Build-Tools | 34.0.0 (build); 35.0.0 recommended for manual 16 KB APK alignment |
| Android NDK (Side by side) | 26.2.11394342 |
| CMake | 3.22.1 recommended (CMakeLists requires at least 3.12) |
| Minimum Android version | Android 8.0 / API 26 |

In Android Studio, open **Tools > SDK Manager**.
1. Under **SDK Platforms**, install Android 14 (API 34).
2. Under **SDK Tools**, enable **Show Package Details**.
3. Install Android SDK Platform-Tools, Android SDK Build-Tools 34.0.0, NDK (Side by side) 26.2.11394342, and CMake 3.22.1.
4. In Android Studio's Gradle settings, select JDK 17. On a command line, set `JAVA_HOME` to your own JDK 17 installation.

## 2. Clone and configure the project

```sh
git clone https://github.com/vinterely/samp-android-launcher-32-64bit.git
cd samp-android-launcher-32-64bit
```

Open the root folder in Android Studio (the folder containing `settings.gradle` and `gradlew.bat`). Allow Gradle sync to finish. First-time setup requires internet access to obtain Gradle, plugins, and dependencies.

Android Studio normally writes `local.properties`. If it does not, copy `local.properties.example` to `local.properties` and replace the example path with your installed Android SDK path:

```properties
# Windows example — change to your own path
sdk.dir=C:/Android/Sdk
```

```properties
# Linux example — change to your own path
sdk.dir=/home/your-user/Android/Sdk
```

You can also configure `ANDROID_HOME` in your local environment. The project's `ndkVersion` selects the required side-by-side NDK. Do not copy another developer's `local.properties` or commit yours. Never add signing credentials to it.

### 2.1 Native build dependencies

The development snapshot includes the native libraries, controller SDK, and game-data directories listed below at their original paths. Keep them intact to reproduce the tested ARM32 and ARM64 builds. No separate dependency-restoration step is needed when all these files are present.

| Dependency | Required project location |
| --- | --- |
| GTA:SA native engine (ARM32 and ARM64) | `app/src/main/jniLibs/armeabi-v7a/libGTASA.so` and `app/src/main/jniLibs/arm64-v8a/libGTASA.so` |
| OpenAL native libraries | `app/src/main/jniLibs/armeabi-v7a/libOpenAL32.so` and `app/src/main/jniLibs/arm64-v8a/libOpenAL64.so` |
| SCAnd library | `app/src/main/jniLibs/armeabi-v7a/libSCAnd.so` and `app/src/main/jniLibs/arm64-v8a/libSCAnd.so` |
| ImmEmulatorJ (ARM32) | `app/src/main/jniLibs/armeabi-v7a/libImmEmulatorJ.so` |
| BASS native audio SDK | ABI-specific `libbass.so` files in `app/src/main/cpp/multiplayer/vendor/bass/libs/<ABI>/` |
| Controller SDK | `app/libs/com.bda.controller.jar` |
| Compatible game data, text, textures and audio | The corresponding `app/src/main/assets/data/`, `audio/`, `Text/`, `Textures/`, `social club/` and `socialclub/` directories |

If a dependency is missing, restore the matching version from your original project or an authorized source. Keep all applicable third-party license notices, and only redistribute files you have permission to publish. Additional game data may still be needed to run the client.

## 3. Build a debug APK (no private key or Firebase required)

From the repository root:

**Windows (Command Prompt):**
```bat
gradlew.bat --version
gradlew.bat :app:assembleVer_releaseDebug
```

**Windows (PowerShell):**
```powershell
.\gradlew.bat --version
.\gradlew.bat :app:assembleVer_releaseDebug
```

**Linux / macOS:**
```sh
chmod +x gradlew
./gradlew --version
./gradlew :app:assembleVer_releaseDebug
```

Android Studio alternative: open **Build Variants**, choose `ver_releaseDebug` for the app module, then use **Build > Build APK(s)**.

The Android Gradle plugin signs debug builds with the developer's local debug key automatically. No release JKS is needed. The output is normally in `app/build/outputs/apk/ver_release/debug/`; locate `mobile-game-debug.apk` there (the exact filename may depend on the task output).

On Windows, list generated APKs with:
```powershell
Get-ChildItem app/build/outputs/apk -Recurse -Filter *.apk
```

Use `--offline` only after a normal build has cached every required dependency. If the first build fails offline, rerun without that flag. Native compilation for two ABIs may take several minutes.

## 4. Install and test your build

Connect a test device with USB debugging enabled. From the project root (replace the APK path if needed):
```sh
adb devices
adb install -r app/build/outputs/apk/ver_release/debug/mobile-game-debug.apk
```

Test both supported ABIs on appropriate devices. Check startup, launcher downloads, server selection, in-game controls, voice chat if configured, and exiting the game. Your debug-signed APK cannot replace an installed official package signed with a different certificate. Do not uninstall a user's official app or its data without consent.

Before distributing an independent fork, choose a distinct `applicationId` in `app/build.gradle`. Check native code, storage paths, manifest providers, deep links, and backend configuration for dependencies on the original package name before renaming. Preserve the Java namespace/JNI class paths unless you deliberately update all related references.

## 5. Build and sign a release with your own key

To compile an unsigned release, run one of these commands:

```bat
gradlew.bat :app:assembleVer_releaseRelease
```
```sh
./gradlew :app:assembleVer_releaseRelease
```

Look in `app/build/outputs/apk/ver_release/release/`. The project names outputs `mobile-game-<buildType>.apk`; verify the actual filename before using it. A release variant without a signing configuration is not an installable signed release.

**Recommended signing workflow in Android Studio:**

1. Select **Build > Generate Signed Bundle / APK** and choose **APK**.
2. Select module `app`, then **Create new...** to create your own keystore outside this repository. Choose a private key alias and strong passwords.
3. Save a secure backup of that keystore. Keep passwords in a password manager or a secure CI secret store.
4. Select the `ver_releaseRelease` flavor/build type and generate the signed APK.
5. Verify the resulting APK and install it on a test device before distributing it.

Alternatively, advanced users can align an unsigned APK with Build-Tools 35.0.0 or later and then sign using `apksigner`. Replace the paths with your actual filenames and key:
```sh
zipalign -P 16 -f -v 4 unsigned.apk aligned.apk
apksigner sign --ks /path/to/your-own-keystore.jks --ks-key-alias your-key --out signed.apk aligned.apk
apksigner verify --verbose --print-certs signed.apk
```
Do not pass passwords in command arguments or commit them. Do not modify the APK after signing. The signer certificate must remain consistent for updates to your own application. The original operator's private key is deliberately not included.

## 6. Recreate optional Firebase configuration

Basic debug compilation does not need Firebase project configuration. Analytics and crash-reporting integrations are optional; calls in the launcher are guarded when Firebase is unavailable. Test optional features on your own build.

To enable Firebase:

1. Create your own project in the [Firebase Console](https://console.firebase.google.com/).
2. Register an Android app with your chosen `applicationId` (it must exactly match your build variant).
3. Download that app's generated `google-services.json`.
4. Place it at `app/google-services.json`. Do not reuse the original operator's Firebase project.
5. Enable only the Firebase products you actually use. The project conditionally applies the Google Services and Crashlytics Gradle plugins when this local file exists.
6. Sync Gradle and build again. Test analytics, push notifications, and crash reporting only if you configured them.
7. Set Firebase Security Rules, restrict API keys where appropriate, and set up App Check if your backend requires it. Firebase configuration is client-visible; it is not an authorization boundary.

Firebase setup guide: https://firebase.google.com/docs/android/setup

## 7. What was deliberately excluded from the community snapshot?

| Excluded | How to recreate safely |
| --- | --- |
| Original release `*.jks` / keystore, aliases and passwords | Generate your own signing key using Section 5; debug uses the automatic local key. |
| Original explicit Gradle signing configurations | Android Studio can sign a release with your own keystore without storing passwords in tracked files. |
| Original `google-services.json` | Generate your own file as in Section 6, or leave omitted for a basic build. |
| Developer machine `local.properties` | Generate your own as in Section 2; only a sample is tracked. |
| Local Git history, caches, build outputs, APK/AAB files and logs | Clone the public repository and rebuild with Gradle; these are not source requirements. |

Do not add private keys, payment credentials, administrative tokens, service-account JSON, or user data to the client or Git. The included `.gitignore` helps prevent accidental commits but does not protect secrets already committed to history.

## 8. Server and game data configuration

A community build is not an official update of the original launcher. Review backend URLs, server addresses, update/download endpoints, and payment integration in the Java and native source before deploying. Point them to infrastructure you own or have permission to use. Never embed privileged API credentials. Validate authentication, permissions, transactions, and client requests on the server rather than trusting APK code or signatures alone.

Provide your own lawful GTA:SA game data where required. Do not redistribute proprietary game files or third-party components without permission; retain the applicable dependency licenses and copyright notices.

## Troubleshooting

| Problem | Suggested check |
| --- | --- |
| SDK location not found | Create your own `local.properties` or configure `ANDROID_HOME`. |
| Unsupported Java version | Check `gradlew --version`; use JDK 17. |
| NDK or CMake missing | Install NDK 26.2.11394342 and CMake 3.22.1 in the SDK Manager. |
| Gradle cannot download dependencies | Use working internet access on the first build; don't use `--offline` yet. |
| Google Services reports no matching client | Remove the optional local file or regenerate it for your exact application ID. |
| APK cannot update an existing app | The installed app may use another signing certificate; use a different application ID for your own fork. |
| Native or device-specific crash | Verify both ABIs, game data, device architecture, and native logs; do not assume that compilation proves runtime compatibility. |

Official references: [Android app signing](https://developer.android.com/studio/publish/app-signing) · [zipalign](https://developer.android.com/tools/zipalign) · [apksigner](https://developer.android.com/tools/apksigner) · [Firebase Android setup](https://firebase.google.com/docs/android/setup).


## Local build verification — 2026-12-20

The sanitized source was compiled on Windows with JDK 17, SDK 34, NDK 26.2.11394342, Gradle 8.9, and dependencies already present on the local development machine in the paths listed in Section 2.1. Third-party components retain their applicable licenses. No original signing keystore or personal Firebase configuration was used.

| Task | Result | Output |
| --- | --- | --- |
| `:app:assembleVer_releaseDebug` | BUILD SUCCESSFUL (2m 4s); repeated after comment cleanup, BUILD SUCCESSFUL (35s) | `app/build/outputs/apk/ver_release/debug/mobile-game-debug.apk` (68,172,033 bytes) |
| `:app:assembleVer_releaseRelease` | BUILD SUCCESSFUL (6m 3s) | `app/build/outputs/apk/ver_release/release/mobile-game-release.apk` (63,762,694 bytes) |

The debug APK ZIP integrity check passed, both ARM32 and ARM64 native-library directories were present, and `apksigner verify` confirmed a valid Android Debug certificate. The release output is intentionally not signed with a release key. Gradle/CMake reported non-fatal deprecation and project-declaration warnings. These compilation tests were performed on this development copy, not on a fresh public checkout or on a physical Android device. Test your own signed APK on compatible devices before distributing it.
