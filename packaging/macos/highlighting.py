"""Build the KDE highlighter against the same Qt distribution as the macOS app."""

from pathlib import Path
import platform
import subprocess
import sys
import tarfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "shared"))
from source_files import download, sha256

VERSION = "6.13.0"  # Supports the macOS bundle's Qt 6.8.3.
BASE_URL = "https://download.kde.org/Attic/frameworks/6.13/"
COMPONENTS = {
    "extra-cmake-modules": "7006017c00c817ff4c056995146d271791d1487a398d39ea6cac1cd59a8bf402",
    "syntax-highlighting": "d6f19bb886d6e1c7251d813497f14ecc9dac413253764eb61a8f3a836806450d",
}


def build(qt, work):
    prefix = work / "kde"
    downloads = work / "runtime-sources" / "KDE"
    downloads.mkdir(parents=True, exist_ok=True)
    records = []
    for name, digest in COMPONENTS.items():
        release = f"{name}-{VERSION}"
        archive = downloads / f"{release}.tar.xz"
        url = BASE_URL + archive.name
        if not archive.is_file() or sha256(archive) != digest:
            download(url, archive, digest)
        source = work / release
        with tarfile.open(archive, "r:xz") as files:
            files.extractall(work, filter="data")
        target = work / f"build-{name}"
        options = ["-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DBUILD_TESTING=OFF",
                   f"-DCMAKE_INSTALL_PREFIX={prefix}", f"-DCMAKE_PREFIX_PATH={qt};{prefix}"]
        if name == "extra-cmake-modules":
            options += ["-DBUILD_HTML_DOCS=OFF", "-DBUILD_MAN_DOCS=OFF", "-DBUILD_QTHELP_DOCS=OFF"]
        else:
            options += [f"-DCMAKE_OSX_ARCHITECTURES={platform.machine()}", "-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0",
                        "-DBUILD_SHARED_LIBS=ON", "-DKF_SKIP_PO_PROCESSING=ON",
                        "-DQRC_SYNTAX=ON", "-DCMAKE_DISABLE_FIND_PACKAGE_Qt6Quick=ON",
                        "-DKDE_INSTALL_USE_QT_SYS_PATHS=OFF", "-DKDE_INSTALL_LIBDIR=lib",
                        "-DCMAKE_INSTALL_NAME_DIR=@rpath", "-DCMAKE_INSTALL_RPATH=@loader_path"]
        subprocess.run(["cmake", "-S", str(source), "-B", str(target), *options], check=True)
        subprocess.run(["cmake", "--build", str(target), "--parallel", "3"], check=True)
        subprocess.run(["cmake", "--install", str(target)], check=True)
        records.append(f"{release}\n{url}\nSHA-256 {digest}")
    (downloads / "build-sources.txt").write_text("\n\n".join(records) + "\n", encoding="utf-8")


if __name__ == "__main__":
    build(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
