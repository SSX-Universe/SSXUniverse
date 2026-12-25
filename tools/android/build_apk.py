"""Builds the Android app: the program with CMake and the NDK, then the package with the SDK's own tools.

    python tools/android/build_apk.py [--abi arm64-v8a --abi x86_64] [--install]

Writes build/android/SSXUniverse.apk, signed with a debug key made in build/android (so it is for testing: a release
needs a key of the project's own). Needs the Android SDK (ANDROID_HOME, else its usual folder) with an NDK, a platform,
build-tools and CMake, a JDK, and dxc from the Vulkan SDK, as every build does. SDL's source is taken from a build
folder that has it already (FetchContent fetches it otherwise). See docs/adr/0008-android.md.
"""
import argparse
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build" / "android"
MIN_SDK = 29
EXE = ".exe" if os.name == "nt" else ""
BAT = ".bat" if os.name == "nt" else ""


def newest(folder: Path) -> Path:
    found = [p for p in folder.iterdir() if p.is_dir()] if folder.is_dir() else []
    if not found:
        sys.exit(f"nothing installed in {folder}: use Android Studio's SDK manager")
    key = lambda p: [int(n) if n.isdigit() else -1 for n in p.name.replace("android-", "").replace("-", ".").split(".")]
    return max(found, key=key)


def run(*args, **more):
    done = subprocess.run([str(a) for a in args], **more)
    if done.returncode:
        sys.exit(f"failed ({done.returncode}): {args[0]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--abi", action="append", help="arm64-v8a (phones; the default) or x86_64 (the emulator)")
    parser.add_argument("--install", action="store_true", help="put it on the connected phone or emulator")
    parser.add_argument("--out", type=Path, default=OUT, help="where the package is made")
    options = parser.parse_args()
    out = options.out.resolve()
    abis = options.abi or ["arm64-v8a"]

    usual = Path(os.environ.get("LOCALAPPDATA", "")) / "Android/Sdk" if os.name == "nt" else Path.home() / "Android/Sdk"
    sdk = Path(os.environ.get("ANDROID_HOME") or usual)
    ndk, tools, platform = newest(sdk / "ndk"), newest(sdk / "build-tools"), newest(sdk / "platforms")
    cmake_bin = newest(sdk / "cmake") / "bin"
    java = Path(os.environ["JAVA_HOME"]) / "bin" if os.environ.get("JAVA_HOME") else Path(shutil.which("javac") or sys.exit("no JDK")).parent
    out.mkdir(parents=True, exist_ok=True)

    sdl = next(iter(sorted((ROOT / "build").glob("*/_deps/sdl3-src"))), None)
    libraries = {}
    for abi in abis:
        build = ROOT / "build" / f"android-{abi}"
        configure = [cmake_bin / f"cmake{EXE}", "-S", ROOT, "-B", build, "-G", "Ninja",
                     f"-DCMAKE_MAKE_PROGRAM={(cmake_bin / f'ninja{EXE}').as_posix()}",
                     f"-DCMAKE_TOOLCHAIN_FILE={(ndk / 'build/cmake/android.toolchain.cmake').as_posix()}",
                     f"-DANDROID_ABI={abi}", f"-DANDROID_PLATFORM=android-{MIN_SDK}", "-DANDROID_STL=c++_static",
                     "-DCMAKE_BUILD_TYPE=Release", "-DSSX_BUILD_TESTS=OFF"]
        if sdl:
            configure.append(f"-DFETCHCONTENT_SOURCE_DIR_SDL3={sdl.as_posix()}")
        if not (build / "build.ninja").exists():
            run(*configure)
        run(cmake_bin / f"cmake{EXE}", "--build", build)
        libraries[abi] = [build / "app/libmain.so", *sorted((build / "app/modules").glob("lib*.so"))]
        if not sdl:
            sdl = build / "_deps/sdl3-src"

    # The Java side: SDL's activity and ours.
    jar = platform / "android.jar"
    classes, dex = out / "classes", out / "dex"
    for folder in (classes, dex, out / "res"):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
    sources = [*(sdl / "android-project/app/src/main/java").rglob("*.java"), *(ROOT / "android/java").rglob("*.java")]
    listing = out / "sources.txt"
    listing.write_text("\n".join(f'"{s.as_posix()}"' for s in sources), encoding="utf-8")
    run(java / f"javac{EXE}", "-nowarn", "-Xlint:-options", "-source", "11", "-target", "11", "-encoding", "UTF-8",
        "-classpath", jar, "-d", classes, f"@{listing}")
    run(tools / f"d8{BAT}", "--release", "--min-api", MIN_SDK, "--lib", jar, "--output", dex, *classes.rglob("*.class"))

    icon = out / "res/mipmap-xxxhdpi/icon.png"
    icon.parent.mkdir()
    shutil.copy(ROOT / "assets/icon/ssx_universe.png", icon)
    run(tools / f"aapt2{EXE}", "compile", "--dir", out / "res", "-o", out / "res.zip")
    bare, aligned, apk = out / "bare.apk", out / "aligned.apk", out / "SSXUniverse.apk"
    run(tools / f"aapt2{EXE}", "link", "-o", bare, "-I", jar, "--manifest", ROOT / "android/AndroidManifest.xml",
        "--debug-mode", out / "res.zip")
    strip = next((ndk / "toolchains/llvm/prebuilt").glob(f"*/bin/llvm-strip{EXE}"))
    with zipfile.ZipFile(bare, "a") as package:
        package.write(dex / "classes.dex", "classes.dex", zipfile.ZIP_DEFLATED)
        for abi, files in libraries.items():
            for library in files:
                small = out / library.name
                run(strip, "--strip-unneeded", "-o", small, library)
                # Stored, not packed: the system maps them straight from the package.
                package.write(small, f"lib/{abi}/{library.name}", zipfile.ZIP_STORED)
    run(tools / f"zipalign{EXE}", "-f", "-P", "16", "4", bare, aligned)
    key = out / "debug.keystore"
    if not key.exists():
        run(java / f"keytool{EXE}", "-genkeypair", "-keystore", key, "-storepass", "android", "-alias", "debug", "-keyalg",
            "RSA", "-validity", "10000", "-dname", "CN=SSX Universe debug")
    run(tools / f"apksigner{BAT}", "sign", "--ks", key, "--ks-pass", "pass:android", "--out", apk, aligned)
    print(f"{apk} ({apk.stat().st_size / 1e6:.1f} MB)")
    if options.install:
        run(sdk / f"platform-tools/adb{EXE}", "install", "-r", apk)


if __name__ == "__main__":
    main()
