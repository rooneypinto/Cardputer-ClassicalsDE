Import("env")
import shutil
from pathlib import Path


def export_firmware_binaries(source, target, env):
    build_dir = Path(env.subst("$BUILD_DIR"))
    project_dir = Path(env.subst("$PROJECT_DIR"))
    dist_dir = project_dir / "dist"
    dist_dir.mkdir(parents=True, exist_ok=True)

    firmware_bin = build_dir / "firmware.bin"
    launcher_bin = dist_dir / "Cardputer-ClassicalsDE-M5Launcher.bin"

    if firmware_bin.exists():
        shutil.copy2(firmware_bin, launcher_bin)
        size_kb = launcher_bin.stat().st_size / 1024.0
        print(f"[export_bin] Exported M5Launcher binary: {launcher_bin} ({size_kb:.1f} KB)")

    bootloader_bin = build_dir / "bootloader.bin"
    partitions_bin = build_dir / "partitions.bin"
    merged_bin = dist_dir / "Cardputer-ClassicalsDE-Merged.bin"
    esptool = env.subst("$OBJCOPY")
    platform = env.PioPlatform()
    esptool_py = Path(platform.get_package_dir("tool-esptoolpy") or "") / "esptool.py"

    if (
        firmware_bin.exists()
        and bootloader_bin.exists()
        and partitions_bin.exists()
        and esptool_py.exists()
    ):
        python_exe = env.subst("$PYTHONEXE")
        cmd = (
            f'"{python_exe}" "{esptool_py}" --chip esp32s3 merge_bin '
            f'-o "{merged_bin}" '
            f'0x0 "{bootloader_bin}" '
            f'0x8000 "{partitions_bin}" '
            f'0x10000 "{firmware_bin}"'
        )
        rc = env.Execute(cmd)
        if rc == 0 and merged_bin.exists():
            size_kb = merged_bin.stat().st_size / 1024.0
            print(f"[export_bin] Exported standalone merged binary: {merged_bin} ({size_kb:.1f} KB)")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", export_firmware_binaries)
