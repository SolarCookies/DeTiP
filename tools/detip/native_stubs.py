"""Link stubs for the native program: a definition for every symbol the native program still calls without one.

  python tools/detip/native_stubs.py <link log> [<build dir>]

The link log is lld-link's output with no error limit (CMakeLists.txt sets /errorlimit:0 on detip_native). Each
"undefined symbol" line names a function (or variable) in its demangled form. The generator finds the project's headers
that declare that name, then writes one file per header, app/stubs/stubs_<header path>.cpp, which
includes only that header (headers that clash with each other never meet) and defines each symbol with its exact
demangled signature: a function logs its name once (stubs::Hit) and gives back a zeroed value (stubs::Zero); a
variable is zero initialised. Every round's files are compiled together with tools/detip/native_check.ps1 in both pointer modes; a stub that
does not compile against its header (an overload the header does not declare, a type it does not name) moves to
the next header that declares the name, and is listed at the end if none fits.

Given the build directory, the libraries' defined symbols are read with llvm-nm: a stub whose bare name a native
definition already has (under another namespace or signature) is marked a mismatch, in its comment and in what it
logs, because there the real function exists and the caller's declaration is what needs fixing.

Run it again after real definitions land: it starts from the newest link log, so stubs for functions that are native
now drop out by themselves. app/stubs/stub_support.h and stub_support.cpp are not generated.
"""

import collections
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NATIVE = ROOT
STUBS = os.path.join(NATIVE, "app", "stubs")
PREFIX = "stubs_"
SKIP_DIRS = (".git", "docs", "game_files", "out", "thirdparty", "tools", os.path.join("app", "stubs"))
QUALIFIED = re.compile(r"detip::native::(?:\w+::)*\w+")


class Symbol:
    """One undefined symbol: its demangled text, qualified name, bare name and kind."""

    def __init__(self, text):
        self.text = text.strip()
        call = re.search(r"(detip::native::(?:\w+::)*(\w+))\s*\(", self.text)
        if call:
            self.qualified, self.bare, self.function = call.group(1), call.group(2), True
        else:
            data = re.search(r"(detip::native::(?:\w+::)*(\w+))\s*$", self.text)
            self.qualified, self.bare, self.function = (data.group(1), data.group(2), False) if data else (None, None, False)
        self.mismatch = False

    def usable(self):
        """Only free functions and variables in detip::native namespaces, nothing in an anonymous namespace or a class
        member (a demangled member has an access specifier)."""
        if not self.qualified or "anonymous namespace" in self.text:
            return False
        return not re.match(r"(public|private|protected):", self.text)

    def definition(self):
        """The stub's C++ text: the demangled signature with the calling convention dropped, and a body."""
        signature = Plain(self.text)
        if not self.function:
            return f"{signature}{{}};"
        label = ("mismatch, a native definition has another signature: " if self.mismatch else "") + self.qualified
        hit = f'[[maybe_unused]] static const bool hit = stubs::Hit("{label}");'
        returns_void = signature.startswith("void ") and not signature.startswith(("void *", "void const *", "void volatile *", "void ("))
        body = f"{{\n  {hit}\n}}" if returns_void else f"{{\n  {hit}\n  return stubs::Zero<decltype([] {{}})>{{}};\n}}"
        return f"{signature} {body}"


def UndefinedSymbols(log):
    with open(log, encoding="utf-8", errors="ignore") as f:
        found = {m.group(1).strip() for m in (re.search(r"undefined symbol: (.*)$", line) for line in f) if m}
    return [Symbol(text) for text in sorted(found)]


def HeaderIndex():
    """{bare name: [header paths relative to the root]} for every name a header declares (a line with name( that ends in
    a semicolon), stubs and third party code left out."""
    index = collections.defaultdict(list)
    declaration = re.compile(r"\b(\w+)\s*\(")
    for root, dirs, files in os.walk(NATIVE):
        relative_root = os.path.relpath(root, NATIVE)
        if any(relative_root == d or relative_root.startswith(d + os.sep) for d in SKIP_DIRS):
            dirs[:] = []
            continue
        for name in files:
            if not name.endswith(".h"):
                continue
            path = os.path.join(root, name)
            relative = os.path.relpath(path, NATIVE).replace("\\", "/")
            with open(path, encoding="utf-8", errors="ignore") as f:
                text = f.read()
            # Join wrapped declarations onto one line so "name(...);" is seen whole.
            for statement in re.split(r"[;{}]", text):
                for m in declaration.finditer(statement):
                    if relative not in index[m.group(1)]:
                        index[m.group(1)].append(relative)
            for m in re.finditer(r"\bextern\b[^;]*?\b(\w+)\s*;", text):
                if relative not in index[m.group(1)]:
                    index[m.group(1)].append(relative)
    return index


def DefinedNames(build):
    """The bare names of every function the native libraries define (llvm-nm, demangled)."""
    names = set()
    for root, _, files in os.walk(build):
        for name in files:
            if not (name.startswith("detip_") and name.endswith(".lib")):
                continue
            result = subprocess.run(["llvm-nm", "--defined-only", "--demangle", os.path.join(root, name)], capture_output=True, text=True, errors="ignore")
            for line in result.stdout.splitlines():
                m = re.search(r"detip::native::(?:\w+::)*(\w+)\s*\(", line)
                if m:
                    names.add(m.group(1))
    return names


UNPLACED_FILE = PREFIX + "_unplaced.cpp"
# What the fallback file includes for types a forward declaration cannot stand for (templates, enums, std::span).
UNPLACED_INCLUDES = ("<span>", '"core/native_ptr.h"', '"cue/cue_engine.h"', '"platform/platform_audio.h"', '"render/render_types.h"')


def WriteUnplacedFile(symbols):
    """The fallback for symbols no header fits (declared only in a .cpp, or in a header that does not compile alone):
    the structs and classes their signatures name forward declared, each function declared in its namespace, then
    stubbed."""
    path = os.path.join(STUBS, UNPLACED_FILE)
    lines = [
        "// Generated by tools/detip/native_stubs.py: link stubs for functions no header declares on its own (declared only in a .cpp, or in a header that does not compile alone).",
        "// Do not edit; see stub_support.h.",
        "",
        '#include "app/stubs/stub_support.h"',
        *[f"#include {include}" for include in UNPLACED_INCLUDES],
        "",
    ]
    tags = set()
    for symbol in symbols:
        for m in re.finditer(r"\b(struct|class) detip::native::((?:\w+::)*)(\w+)(?!\s*<)", symbol.text):
            tags.add((m.group(1), m.group(2).rstrip(":"), m.group(3)))
    for kind, namespace, name in sorted(tags):
        lines.append(f"namespace detip::native{'::' + namespace if namespace else ''} {{ {kind} {name}; }}")
    lines += ["", "namespace stubs = detip::native::app::stubs;", ""]
    for symbol in symbols:
        signature = Plain(symbol.text)
        namespace, _, _ = symbol.qualified.rpartition("::")
        lines.append(f"// {symbol.text}")
        if symbol.function:
            lines.append(f"namespace {namespace} {{ {signature.replace(symbol.qualified + '(', symbol.bare + '(', 1)}; }}")
        lines.append(symbol.definition())
        lines.append("")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    return path


def Plain(text):
    """A demangled signature as C++ source: no calling convention, a dynamic std::span extent spelled as the default."""
    return text.replace("__cdecl ", "").replace(" __cdecl", "").replace("__cdecl", "").replace(", -1>", ">")


def StubFileName(header):
    return PREFIX + header[: -len(".h")].replace("/", "__") + ".cpp"


def WriteStubFile(header, symbols):
    path = os.path.join(STUBS, StubFileName(header))
    lines = [
        f"// Generated by tools/detip/native_stubs.py: link stubs for what {header} declares and nothing defines yet.",
        "// Do not edit; give the function a real native definition and run the generator again.",
        "",
        '#include "app/stubs/stub_support.h"',
        f'#include "{header}"',
        "",
        "namespace stubs = detip::native::app::stubs;",
        "",
    ]
    for symbol in symbols:
        if symbol.mismatch:
            lines.append("// MISMATCH: a native definition of this name exists with another namespace or signature.")
        lines.append(f"// {symbol.text}")
        lines.append(symbol.definition())
        lines.append("")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    return path


# Files per native_check call: the paths go on one command line, which Windows caps at 32767 characters.
COMPILE_BATCH = 50


def CompileErrors(paths, bits):
    """{stub file path: set of line numbers with an error} for the files, compiled in batches in one pointer mode."""
    output = ""
    for start in range(0, len(paths), COMPILE_BATCH):
        relatives = [os.path.relpath(p, ROOT).replace("\\", "/") for p in paths[start : start + COMPILE_BATCH]]
        command = ["pwsh", "-NoProfile", "-File", os.path.join(ROOT, "tools", "detip", "native_check.ps1"), "-Jobs", "4", "-Path", ",".join(relatives)]
        if bits == 32:
            command += ["-Bits", "32"]
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, errors="ignore")
        batch = re.sub(r"\x1b\[[0-9;]*m", "", result.stdout + result.stderr)
        if not re.search(r"\d+ files, \d+ failed", batch):
            sys.exit("native_check did not run:\n" + batch[-2000:])
        output += batch
    errors = collections.defaultdict(set)
    names = {os.path.basename(p): p for p in paths}
    # native_check prints "FAILED <file>" and then that file's compiler output; an error in any file other than the stub
    # file itself (its header) fails the whole file (line 0).
    current = None
    for line in output.splitlines():
        failed = re.match(r"FAILED\s+(\S+\.cpp)", line.strip())
        if failed:
            current = names.get(os.path.basename(failed.group(1).replace("\\", "/")))
            if current is not None:
                errors[current]  # a failed file with no error line found still counts
            continue
        if line.startswith("ok ") or re.match(r"\d+ files, ", line):
            current = None
            continue
        error = re.search(r"([^\s:]+(?::[^\s:]+)?):(\d+):\d+: (?:fatal )?error", line)
        if error and current is not None:
            if os.path.basename(error.group(1).replace("\\", "/")) == os.path.basename(current):
                errors[current].add(int(error.group(2)))
            else:
                errors[current].add(0)
    for path in list(errors):
        if not errors[path]:
            errors[path].add(0)
    return errors


def FailingStubs(path, symbols, error_lines):
    """The symbols whose stub holds one of the error lines; every symbol when an error is outside all stubs."""
    with open(path, encoding="utf-8") as f:
        text = f.read().split("\n")
    failing = set()
    current = None
    outside = False
    for number, line in enumerate(text, 1):
        if line.startswith("// ") and not line.startswith("// Generated") and not line.startswith("// Do not"):
            current = line[3:]
        if number in error_lines:
            if current is None:
                outside = True
            else:
                failing.add(current)
    if outside or 0 in error_lines:
        failing = {s.text for s in symbols}
    return failing


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    symbols = [s for s in UndefinedSymbols(sys.argv[1]) if s.usable()]
    if len(sys.argv) == 3:
        defined = DefinedNames(sys.argv[2])
        for symbol in symbols:
            symbol.mismatch = symbol.bare in defined
    index = HeaderIndex()
    os.makedirs(STUBS, exist_ok=True)
    for name in os.listdir(STUBS):
        if name.startswith(PREFIX):
            os.remove(os.path.join(STUBS, name))

    candidates = {s.text: list(index.get(s.bare, [])) for s in symbols}
    by_text = {s.text: s for s in symbols}
    unplaced = [s.text for s in symbols if not candidates[s.text]]
    pending = {s.text for s in symbols if candidates[s.text]}
    placed = collections.defaultdict(list)
    while pending:
        round_ = collections.defaultdict(list)
        for text in sorted(pending):
            round_[candidates[text][0]].append(by_text[text])
        pending = set()
        groups = {header: placed[header] + group for header, group in round_.items()}
        paths = {header: WriteStubFile(header, group) for header, group in groups.items()}
        errors = collections.defaultdict(set)
        for bits in (64, 32):
            for path, lines in CompileErrors(list(paths.values()), bits).items():
                errors[path] |= lines
        for header, group in sorted(groups.items()):
            path = paths[header]
            failing = FailingStubs(path, group, errors[path]) if errors.get(path) else set()
            kept = [s for s in group if s.text not in failing]
            if failing:
                if kept:
                    WriteStubFile(header, kept)
                else:
                    os.remove(path)
                for text in failing:
                    candidates[text].pop(0)
                    (pending.add(text) if candidates[text] else unplaced.append(text))
            placed[header] = kept
            print(f"{header}: {len(kept)} stubs" + (f", {len(failing)} moved on" if failing else ""), flush=True)

    # A last check of every stub file, repeated until all compile: clang stops after 20 errors, so a file whose failing
    # stubs were moved on can still hold stubs that were never tested. What fails here goes to the fallback file.
    while True:
        paths = {os.path.join(STUBS, StubFileName(h)): h for h, g in placed.items() if g}
        errors = collections.defaultdict(set)
        for bits in (64, 32):
            for path, lines in CompileErrors(list(paths), bits).items():
                errors[path] |= lines
        if not errors:
            break
        for path, lines in errors.items():
            header = paths[path]
            failing = FailingStubs(path, placed[header], lines)
            unplaced += sorted(failing)
            placed[header] = [s for s in placed[header] if s.text not in failing]
            if placed[header]:
                WriteStubFile(header, placed[header])
            else:
                os.remove(path)
            print(f"check: {header}: {len(failing)} moved to the fallback", flush=True)

    # The fallback file for what no header fits, compiled until every stub left in it compiles.
    fallback = [by_text[text] for text in unplaced if by_text[text].function]
    unplaced = [text for text in unplaced if not by_text[text].function]
    while fallback:
        path = WriteUnplacedFile(fallback)
        errors = collections.defaultdict(set)
        for bits in (64, 32):
            for p, lines in CompileErrors([path], bits).items():
                errors[p] |= lines
        if not errors.get(path):
            break
        failing = FailingStubs(path, fallback, errors[path]) & {s.text for s in fallback}
        if not failing or (len(failing) == len(fallback) and 0 in errors[path]):
            unplaced += [s.text for s in fallback]
            fallback = []
            os.remove(path)
            break
        unplaced += sorted(failing)
        fallback = [s for s in fallback if s.text not in failing]
    if not fallback and os.path.exists(os.path.join(STUBS, UNPLACED_FILE)):
        os.remove(os.path.join(STUBS, UNPLACED_FILE))
    placed[UNPLACED_FILE] = fallback

    total = sum(len(g) for g in placed.values())
    mismatches = sum(1 for g in placed.values() for s in g if s.mismatch)
    print(f"{mismatches} of the stubs are mismatches (a native definition of the name exists)")
    print(f"{total} stubs in {sum(1 for g in placed.values() if g)} files; {len(unplaced)} symbols with no header that fits:")
    for text in sorted(unplaced):
        print("  " + text)


if __name__ == "__main__":
    main()
