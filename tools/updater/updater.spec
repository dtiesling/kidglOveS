# Makes the updater, on the system it is for: a .app on a Mac, one .exe on Windows.
#   KG_IMAGES=folder KG_VERSION=vX.Y.Z pyinstaller tools/updater/updater.spec
# The folder has the images for all handhelds, called kidgloves-BOARD-vX.Y.Z.img.gz. They go inside.
import glob, os, re, sys

images = glob.glob(os.path.join(os.path.abspath(os.environ["KG_IMAGES"]), "kidgloves-*.img.gz"))
assert images, "no images in $KG_IMAGES"
mac = sys.platform == "darwin"
a = Analysis(["app.py"], datas=[("icon.png", "."), *((image, ".") for image in images)], excludes=["PIL"])
pyz = PYZ(a.pure)
common = dict(name="kidglOveS Updater", console=False, icon="icon.png", upx=False)
if mac:
    exe = EXE(pyz, a.scripts, exclude_binaries=True, target_arch="universal2", **common)
    app = BUNDLE(COLLECT(exe, a.binaries, a.datas, name="kidglOveS Updater"), name="kidglOveS Updater.app", icon="icon.png",
        bundle_identifier="io.github.dtiesling.kidgloves.updater",
        version=re.match(r"v?([\d.]*\d|)", os.environ["KG_VERSION"])[1] or "0",
        info_plist={
            "NSRemovableVolumesUsageDescription": "The card of the handheld is a removable volume. The new version goes onto it.",
            "NSRequiresAquaSystemAppearance": True,     # the window has colours of its own
        })
else:
    exe = EXE(pyz, a.scripts, a.binaries, a.datas, **common)
