# FH Vocal Strip: die 11 Modul-Plugins aus ihren Repos einbinden - läuft automatisch beim CMake-Konfigurieren.
#
#   python tools/import_modules.py --dest <build>/pbv/Modules      (macht CMakeLists.txt selbst)
#
# Der Strip ist nur ein Bündel: die Module sind wortwörtlich die Plugins aus ihren eigenen Repos. Woher sie kommen
# (erste Fundstelle gilt):
#   1. Umgebungsvariable FH_MODULES_DIR: Ordner mit den Modul-Repos (neutrale Namen wie modules/ oder die Entwicklungsnamen)
#   2. modules/<name> im Repo: eingecheckte Kopien (tools/vendor_modules.py) - so baut ein frischer Klon
#   3. die Nachbarordner der Entwicklung (PROJECTS)
# Vorbild ist tools/import_modules.py des Mastering-Bündels, erweitert um Plugins, die
# nicht auf dem Kit aufbauen (eigene juce::AudioProcessor-Klasse: Vocal Denoise, Vocal Gate, Vocal Compressor, Vocal Limiter).
#
# Das Skript erzeugt im Build-Ordner:
#   - je Modul den ganzen Quelltext aus Source/ (plus eingebundene Dateien außerhalb von Source/ unter ext/), jede Datei in
#     einen eigenen Namespace pbv_<id> gepackt (gleichnamige Klassen verschiedener Plugins kollidieren sonst)
#   - nur mechanische Anpassungen fürs Bündeln:
#       Kit-Plugin:    createPluginFilter() -> pbv_<id>::createProcessor(), dazu createBareEditor() = Kit-Editor ohne Rahmen
#       eigenes Plugin: createPluginFilter() -> pbv_<id>::createProcessor(), dazu createBareEditor() = der Editor, den das
#                       Plugin sonst in seinen Rahmen (pb::frame::Framed<...>) setzt; JucePlugin_Name -> Name des Plugins
#       pluginStrings() -> pbv_<id>::strings(), Kachelname m.<id> = NAME des Plugins ohne "FH "/"PB ",
#       Wörterbuch-Schlüssel mit anderem Text als ein früherer -> "<id>.<schlüssel>" (pb::tr ist global)
#   - Kopien des Kits in eigenen Plugins (PbI18n, PbPresets, PbFrame mit Vermerk "Kopie aus ... Kit") entfallen: es gilt das
#     Kit des Strips (eine Sprache, ein Preset-System). Gemeinsame Ergänzungen ohne Kit-Gegenstück (PbI18nParams.h, erweitert
#     namespace pb) liegen einmal unter shared/ und nicht in einem Modul-Namespace.
#   - sources.cmake, depends.cmake (ändert sich ein Plugin, konfiguriert CMake beim nächsten Build neu),
#     Embedded.h / EmbeddedStrings.h (Fabrik und Wörterbücher)
# Dateien werden nur geschrieben, wenn sich ihr Inhalt ändert (sonst baut MSBuild alles neu).
#
# Fehler (Abbruch, Build stoppt): Repo fehlt, eine der Anpassungen findet ihr Muster nicht mehr, shared/-Dateien der
# eigenen Plugins unterscheiden sich. Hinweis (kein Abbruch): Kit oder Designsystem eines Plugins weicht vom Stand im Strip
# ab - gebaut wird gegen den Stand im Strip, das Plugin sollte per sync.ps1 nachgezogen werden.
import argparse, hashlib, os, re, sys

PROJECTS = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # Nachbarordner
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Reihenfolge = Reihenfolge der Kette: (ID, Ordner in der Entwicklung, Name unter modules/)
MODULES = [
    ("dn",    "Vocal Denoise",    "fh-vocal-denoise"),
    ("gate",  "Noise Gate",       "fh-vocal-gate"),
    ("tune",  "PB Tune",          "fh-tune"),
    ("eq",    "PB EQ 2",          "fh-eq-2"),
    ("deess", "PB De-Esser",      "fh-de-esser"),
    ("comp",  "Vocal Compressor", "fh-vocal-compressor"),
    ("sat",   "PB Saturation 2",  "fh-saturation-2"),
    ("ens",   "PB Ensemble",      "fh-ensemble"),
    ("dly",   "PB Delay 2",       "fh-delay-2"),
    ("rvb",   "PB Reverb 2",      "fh-reverb-2"),
    ("lim",   "Vocal Limiter",    "fh-vocal-limiter"),
]


def module_dir(folder, name):
    """Ordner eines Modul-Repos nach der Suchreihenfolge oben (None = nicht gefunden)."""
    has_source = lambda d: os.path.isdir(os.path.join(d, "Source"))
    env = os.environ.get("FH_MODULES_DIR", "").strip()
    if env:
        for n in (name, folder):
            if has_source(os.path.join(env, n)):
                return os.path.join(env, n)
        return None
    for d in (os.path.join(HERE, "modules", name), os.path.join(PROJECTS, folder)):
        if has_source(d):
            return d
    return None

# Kit-Dateien, die eigene Plugins als Kopie mitbringen: entfallen (Kit des Strips gilt)
KIT_COPIES = {"PbI18n.h", "PbI18n.cpp", "PbPresets.h", "PbPresets.cpp", "PbFrame.h"}
# Gemeinsame Ergänzungen der eigenen Plugins (namespace pb), einmal und ohne Modul-Namespace
SHARED = {"PbI18nParams.h"}

include_re = re.compile(r'^\s*#\s*include\s+"([^"]+)"')
kit_processor_re = re.compile(r"^class\s+(\w+)\s*(?:final\s*)?:\s*public\s+pb::Processor", re.M)
app_processor_re = re.compile(r"^class\s+(\w+)\s*(?:final\s*)?:\s*public\s+juce::AudioProcessor\b", re.M)
framed_re = re.compile(r"pb::frame::Framed<\s*(\w+)\s*>")
filter_re = re.compile(r"^[ \t]*(?:juce::)?AudioProcessor\s*\*\s*JUCE_CALLTYPE\s+createPluginFilter\s*\(\s*\)", re.M)
filter_body_re = re.compile(r"^[ \t]*(?:juce::)?AudioProcessor\s*\*\s*JUCE_CALLTYPE\s+createPluginFilter\s*\(\s*\)\s*(?:\{[^{}]*\}|.*$)", re.M)
strings_re = re.compile(r"const\s+pb::i18n::Table&\s+pb::i18n::pluginStrings\s*\(\s*\)")
kit_name_re = re.compile(r'^\s*NAME\s+"([^"]+)"', re.M)
app_name_re = re.compile(r'^\s*set\(\s*\w+_PLUGIN_NAME\s+"([^"]+)"\s*\)', re.M)
entry_re = re.compile(r'\{\s*"([^"]+)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\}')

errors, notes = [], []


def fail(msg):
    errors.append(msg)


def read(path):
    return open(path, encoding="utf-8-sig").read()


def closure(repo, files):
    """Alle per #include "..." erreichbaren Dateien des Repos (Kit-Header liegen nicht im Repo und fehlen hier)."""
    seen, todo = [], list(files)
    while todo:
        rel = todo.pop(0).replace("\\", "/")
        if rel in seen:
            continue
        path = os.path.join(repo, rel)
        if not os.path.exists(path):
            continue
        seen.append(rel)
        base = os.path.dirname(rel)
        for line in read(path).splitlines():
            m = include_re.match(line)
            if m:
                todo.append(os.path.normpath(os.path.join(base, m.group(1))).replace("\\", "/"))
    return seen


def all_sources(repo):
    out = []
    base = os.path.join(repo, "Source")
    for root, _, names in os.walk(base):
        for n in sorted(names):
            if n.endswith((".h", ".cpp")):
                out.append(os.path.relpath(os.path.join(root, n), repo).replace("\\", "/"))
    return out


def wrap(text, ns, origin):
    lines = text.splitlines()
    last_include, in_block = -1, False
    for i, line in enumerate(lines):
        s = line.strip()
        if in_block:
            in_block = "*/" not in s
            continue
        if s.startswith("/*"):
            in_block = "*/" not in s
            continue
        if s == "" or s.startswith("//") or s.startswith("#pragma"):
            continue
        if s.startswith("#include"):
            last_include = i
            continue
        break
    if any(l.strip().startswith("#include") for l in lines[last_include + 1:]):
        fail(f"{origin}: #include mitten in der Datei - kann nicht in einen Namespace gepackt werden")
    note = f"// Aus {origin} (erzeugt von tools/import_modules.py beim Konfigurieren), eingepackt in namespace {ns}."
    return "\n".join([note] + lines[: last_include + 1] + ["", f"namespace {ns} {{", ""] + lines[last_include + 1:]
                     + ["", f"}} // namespace {ns}", ""])


def is_kit_copy(text, name):
    """Kopie einer Kit-Datei (Vermerk in der ersten Zeile) bzw. PbFrame.h."""
    first = text.lstrip().splitlines()[0] if text.strip() else ""
    return name == "PbFrame.h" or ("Kopie aus" in first and "Kit" in first)


def bundle_transform(text, rel, mid, kind, plugin_name, header_text, pro=False):
    """Nur, was das Bündeln braucht - keine Änderung am Verhalten des Plugins."""
    name = os.path.basename(rel)
    if kind == "kit" and name == "Plugin.cpp":
        m = kit_processor_re.search(text)
        if not m or not filter_re.search(text):
            fail(f"{mid}: Plugin.cpp ohne pb::Processor-Klasse oder createPluginFilter()")
            return text
        cls = m.group(1)
        # Profi-Linie (PRO): der eigene Editor des Plugins (createEditor), sonst der Kit-Editor ohne Rahmen
        editor = ("{ return static_cast<pb::Processor&> (p).createEditor(); }   // Editor der FH Profi-Linie" if pro else
                  "{ return new pb::Editor (static_cast<pb::Processor&> (p)); }   // Kit-Editor ohne Rahmen")
        text = filter_body_re.sub(
            "std::unique_ptr<juce::AudioProcessor> createProcessor() { return std::make_unique<%s>(); }\n"
            "juce::AudioProcessorEditor* createBareEditor (juce::AudioProcessor& p) %s" % (cls, editor), text, count=1)
    if kind == "app" and name == "PluginProcessor.cpp":
        m = app_processor_re.search(header_text)
        f = framed_re.search(text)
        if not m or not filter_re.search(text) or not f:
            fail(f"{mid}: PluginProcessor ohne juce::AudioProcessor-Klasse, createPluginFilter() oder pb::frame::Framed<Editor>")
            return text
        cls, editor = m.group(1), f.group(1)
        text = filter_body_re.sub(
            "std::unique_ptr<juce::AudioProcessor> createProcessor() { return std::make_unique<%s>(); }\n"
            "juce::AudioProcessorEditor* createBareEditor (juce::AudioProcessor& p) "
            "{ return new %s (static_cast<%s&> (p)); }   // Editor ohne Rahmen" % (cls, editor, cls), text, count=1)
    if kind == "app":
        text = re.sub(r"\bJucePlugin_Name\b", '"%s"' % plugin_name, text)
    if name == "Strings.cpp":
        if not strings_re.search(text):
            fail(f"{mid}: Strings.cpp ohne pb::i18n::pluginStrings()")
        text = strings_re.sub("const pb::i18n::Table& strings()", text)
        text = re.sub(r"(?<![\w:])Table\b", "pb::i18n::Table", text)
    return text


def tree_digest(folder):
    h = {}
    for root, _, names in os.walk(folder):
        for n in names:
            p = os.path.join(root, n)
            rel = os.path.relpath(p, folder).replace("\\", "/")
            data = open(p, "rb").read().replace(b"\r\n", b"\n")
            h[rel] = hashlib.sha1(data).hexdigest()
    return h


def check_shared(repo, folder, sub):
    if not os.path.isdir(os.path.join(repo, sub)):
        return
    mine, theirs = tree_digest(os.path.join(HERE, sub)), tree_digest(os.path.join(repo, sub))
    diff = sorted(k for k in set(mine) | set(theirs) if mine.get(k) != theirs.get(k))
    if diff:
        notes.append(f"{folder}: {sub}/ weicht vom Strip ab ({', '.join(diff[:3])}{' ...' if len(diff) > 3 else ''}) - "
                     f"gebaut wird mit dem Stand im Strip")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dest", required=True)
    dest = os.path.abspath(ap.parse_args().dest)

    out = {}            # relativer Pfad unter dest -> Text
    depends = [os.path.abspath(__file__), os.path.join(HERE, "Source", "Strings.cpp")]
    sources, plugins, strings, names, kinds = [], [], [], [], []
    shared_text = {}

    for mid, folder, vname in MODULES:
        repo = module_dir(folder, vname)
        if repo is None:
            fail(f"{vname}: Modul fehlt (FH_MODULES_DIR, modules/{vname} oder {os.path.join(PROJECTS, folder)})")
            continue
        folder = vname   # Herkunftsangaben mit dem neutralen Namen
        kind = "kit" if os.path.exists(os.path.join(repo, "Source", "Plugin.cpp")) else "app"
        kinds.append((mid, kind))
        cmake = read(os.path.join(repo, "CMakeLists.txt"))
        m = (kit_name_re if kind == "kit" else app_name_re).search(cmake)
        if not m:
            fail(f"{folder}: kein Plugin-Name in CMakeLists.txt")
            plugin_name = folder
        else:
            plugin_name = m.group(1)
        tile = plugin_name[3:] if plugin_name.startswith(("PB ", "FH ")) else plugin_name
        pro = kind == "kit" and re.search(r"^\s*(PRO|CHAIN)\s*$", cmake, re.M) is not None
        names.append((mid, tile))
        check_shared(repo, folder, "kit")
        check_shared(repo, folder, "design")

        files = all_sources(repo)
        files += [f for f in closure(repo, files) if not f.startswith("Source/") and f not in files]
        depends += [os.path.join(repo, "CMakeLists.txt")]
        for root, dirs, _ in os.walk(os.path.join(repo, "Source")):
            depends.append(root)   # neue oder gelöschte Dateien ändern den Ordner
        header_text = ""
        if kind == "app" and os.path.exists(os.path.join(repo, "Source", "PluginProcessor.h")):
            header_text = read(os.path.join(repo, "Source", "PluginProcessor.h"))
        for rel in files:
            src = os.path.join(repo, rel)
            depends.append(src)
            base = os.path.basename(rel)
            raw = read(src)
            if kind == "app" and base in KIT_COPIES:
                if not is_kit_copy(raw, base):
                    fail(f"{folder}/{rel}: heißt wie eine Kit-Datei, ist aber keine Kopie davon")
                continue
            if kind == "app" and base in SHARED:
                norm = raw.replace("\r\n", "\n")
                if base in shared_text and shared_text[base][0] != norm:
                    fail(f"{folder}/{rel}: weicht von {shared_text[base][1]} ab - die eigenen Plugins müssen sie gleich halten")
                shared_text.setdefault(base, (norm, f"{folder}/{rel}"))
                continue
            sub = rel[len("Source/"):] if rel.startswith("Source/") else "ext/" + rel
            text = bundle_transform(raw, rel, mid, kind, plugin_name, header_text, pro)
            if "/" not in sub:
                text = re.sub(r'#include\s+"\.\./', '#include "ext/', text)
            for s in SHARED:
                text = re.sub(r'#include\s+"%s"' % re.escape(s), '#include "../shared/%s"' % s, text)
            key = mid + "/" + sub
            out[key] = wrap(text, "pbv_" + mid, f"{folder}/{rel}")
            if os.path.basename(sub) == "Strings.cpp":
                strings.append((mid, key))
            elif sub.endswith(".cpp"):
                is_plugin = os.path.basename(sub) == ("Plugin.cpp" if kind == "kit" else "PluginProcessor.cpp")
                (plugins if is_plugin else sources).append(key)

    for base, (text, origin) in shared_text.items():
        out["shared/" + base] = f"// Aus {origin} (erzeugt von tools/import_modules.py), gemeinsam für alle eigenen Plugins.\n" + text

    # Gleicher Schlüssel, anderer Text: im späteren Modul umbenennen, damit jedes Plugin seine eigenen Texte behält
    seen = {}
    for k, en, de in entry_re.findall(read(os.path.join(HERE, "Source", "Strings.cpp"))):
        seen[k] = (en, de)
    for mid, key in strings:
        rename = []
        for k, en, de in entry_re.findall(out[key]):
            if k in seen and seen[k] != (en, de):
                rename.append(k)
            else:
                seen.setdefault(k, (en, de))
        if not rename:
            continue
        used = {k: 0 for k in rename}
        for path in [p for p in out if p.startswith(mid + "/")]:
            text = out[path]
            for k in rename:
                if not path.endswith("Strings.cpp"):
                    used[k] += text.count('"' + k + '"')
                text = text.replace('"' + k + '"', '"' + mid + "." + k + '"')
            out[path] = text
        unused = [k for k in rename if not used[k]]
        if unused:
            print(f"  Hinweis {mid}: {', '.join(unused)} im Code nicht wörtlich gefunden (nur im Wörterbuch oder zusammengesetzt)")

    if errors:
        print("FH Vocal Strip - Module können nicht eingebunden werden:", file=sys.stderr)
        for e in errors:
            print("  " + e, file=sys.stderr)
        sys.exit(1)
    for n in notes:
        print("  Hinweis " + n)

    cm = lambda p: os.path.join(dest, p).replace("\\", "/")
    lines = ["# erzeugt von tools/import_modules.py", "set(PBV_MODULE_SOURCES"] + [f'    "{cm(s)}"' for s in sources]
    lines += [")", "set(PBV_EMBEDDED_SOURCES"] + [f'    "{cm(s)}"' for s in plugins]
    lines += [")", "set(PBV_MODULE_STRINGS"] + [f'    "{cm(k)}"' for _, k in strings] + [")", ""]
    out["sources.cmake"] = "\n".join(lines)
    out["depends.cmake"] = "\n".join(["# erzeugt von tools/import_modules.py: ändert sich etwas davon, konfiguriert CMake neu",
                                      "set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS"]
                                     + [f'    "{d}"'.replace("\\", "/") for d in sorted(set(depends))] + [")", ""])

    ids = [mid for mid, _ in strings]
    all_ids = [mid for mid, _, _ in MODULES]
    out["EmbeddedStrings.h"] = ("// erzeugt von tools/import_modules.py: Wörterbücher der eingebetteten Plugins\n#pragma once\n"
        "#include \"PbI18n.h\"\n\n" + "".join(f"namespace pbv_{m} {{ const pb::i18n::Table& strings(); }}\n" for m in ids)
        + "\nnamespace pbv\n{\n    /** Kachelnamen m.<id> = Name des Plugins (aus seiner CMakeLists.txt) ohne \"FH\"/\"PB\". */\n"
        + "    inline const pb::i18n::Table& moduleNames()\n    {\n        static const pb::i18n::Table t {\n"
        + "".join(f'            {{ "m.{m}", "{n}", "{n}" }},\n' for m, n in names)
        + "        };\n        return t;\n    }\n\n"
        + "    inline std::vector<const pb::i18n::Table*> embeddedStrings()\n    {\n        return { "
        + ", ".join(f"&pbv_{m}::strings()" for m in ids) + ", &moduleNames() };\n    }\n}\n")
    out["Embedded.h"] = ("// erzeugt von tools/import_modules.py: eingebettete Plugins (Prozessor- und Editor-Fabrik)\n#pragma once\n"
        "#include <juce_audio_processors/juce_audio_processors.h>\n\n"
        + "".join(f"namespace pbv_{m} {{ std::unique_ptr<juce::AudioProcessor> createProcessor(); "
                  f"juce::AudioProcessorEditor* createBareEditor (juce::AudioProcessor&); }}\n" for m in all_ids)
        + "\nnamespace pbv\n{\n    /** Modul-IDs in der Reihenfolge der Kette. */\n"
        + "    inline const juce::StringArray& embeddedIds()\n    {\n        static const juce::StringArray ids { "
        + ", ".join(f'"{m}"' for m in all_ids) + " };\n        return ids;\n    }\n\n"
        + "    /** true = Plugin baut auf dem Kit auf (pb::Processor), false = eigener juce::AudioProcessor. */\n"
        + "    inline bool embeddedIsKit (const juce::String& id)\n    {\n"
        + "".join(f"        if (id == \"{m}\") return {'true' if k == 'kit' else 'false'};\n" for m, k in kinds)
        + "        return false;\n    }\n\n"
        + "    inline std::unique_ptr<juce::AudioProcessor> createEmbedded (const juce::String& id)\n    {\n"
        + "".join(f"        if (id == \"{m}\") return pbv_{m}::createProcessor();\n" for m in all_ids)
        + "        return {};\n    }\n\n"
        + "    /** Editor des Plugins ohne Rahmen (Kopf mit Name/Presets liegt darin oben und wird von der Ansicht verdeckt). */\n"
        + "    inline juce::AudioProcessorEditor* createEmbeddedEditor (const juce::String& id, juce::AudioProcessor& p)\n    {\n"
        + "".join(f"        if (id == \"{m}\") return pbv_{m}::createBareEditor (p);\n" for m in all_ids)
        + "        return nullptr;\n    }\n}\n")

    # nur Geändertes schreiben, Verwaistes löschen
    written = 0
    for rel, text in out.items():
        path = os.path.join(dest, rel)
        if os.path.exists(path) and open(path, encoding="utf-8").read() == text:
            continue
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        written += 1
    wanted = {os.path.normcase(os.path.join(dest, r)) for r in out}
    for root, _, fnames in os.walk(dest):
        for n in fnames:
            p = os.path.join(root, n)
            if os.path.normcase(p) not in wanted:
                os.remove(p)
    print(f"FH Vocal Strip: {len(MODULES)} Module eingebunden ({len(out)} Dateien, {written} neu geschrieben)")


if __name__ == "__main__":
    main()
