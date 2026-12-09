# FH Vocal Strip: copies the module plugins into modules/<name>/ so that a fresh clone builds on its own.
#
#   python tools/vendor_modules.py            (source: FH_MODULES_DIR, otherwise the development folders)
#
# Copied per module: exactly what tools/import_modules.py reads - CMakeLists.txt (plugin name, PRO flag), the source
# files under Source/ and the files outside Source/ they include (e.g. a shared header), plus a LICENSE file if there is
# one. Not copied: copies of kit files inside stand-alone plugins (the import drops them anyway), build folders, libs/ (JUCE), .git, kit/ and design/ (the bundle builds against its own copies; the
# kit/design comparison in the import is only a note and is skipped when they are missing), notes and docs.
# The target folder of each module is emptied first, so removed files disappear too.
import os, shutil, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import import_modules as im   # MODULES, PROJECTS, all_sources, closure (main() only runs as a script)

HERE = im.HERE
SOURCE_SUFFIXES = (".h", ".cpp", ".hpp", ".inl", ".inc", ".c")


def source_repo(folder, name):
    env = os.environ.get("FH_MODULES_DIR", "").strip()
    for d in ([os.path.join(env, name), os.path.join(env, folder)] if env else []) + [os.path.join(im.PROJECTS, folder)]:
        if os.path.isdir(os.path.join(d, "Source")):
            return d
    return None


def main():
    target_root = os.path.join(HERE, "modules")
    total = 0
    for mid, folder, name in im.MODULES:
        repo = source_repo(folder, name)
        if repo is None:
            print(f"{name}: source repo not found ({folder})", file=sys.stderr)
            sys.exit(1)
        files = im.all_sources(repo)
        files += [f for f in im.closure(repo, files) if not f.startswith("Source/") and f not in files]
        files = [f for f in files if f.endswith(SOURCE_SUFFIXES)]
        # copies of kit files inside stand-alone plugins: the import drops them (the bundle's kit applies)
        files = [f for f in files if not (os.path.basename(f) in im.KIT_COPIES
                                          and im.is_kit_copy(im.read(os.path.join(repo, f)), os.path.basename(f)))]
        files.append("CMakeLists.txt")
        for lic in ("LICENSE", "LICENSE.md", "LICENSE.txt"):
            if os.path.exists(os.path.join(repo, lic)):
                files.append(lic)
        target = os.path.join(target_root, name)
        if os.path.isdir(target):
            shutil.rmtree(target)
        for rel in files:
            dst = os.path.join(target, rel)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(os.path.join(repo, rel), dst)
        total += len(files)
        print(f"  {name:22s} <- {os.path.basename(repo):18s} {len(files)} files")
    print(f"FH Vocal Strip: {len(im.MODULES)} modules copied to modules/ ({total} files)")


if __name__ == "__main__":
    main()
