#!/usr/bin/env python3
"""Compare llvm-readobj COFF reports with Xodi's Xbox loader and Python bindings."""

import argparse
from pathlib import Path
import re

AI = Path(__file__).resolve().parent
ROOT = AI.parent
OUT = AI / "BUILD/3.15.3"
LOADER = ROOT.parents[2] / "xbmc/cores/DllLoader"


def table_symbols(body):
    # The export arrays use single-level _XBOX guards. Reject unfamiliar rows
    # or directives so a change in the source format cannot silently hide gaps.
    body = re.sub(r"#ifdef\s+_XBOX\b(.*?)(?:#else\b.*?)?#endif\b", r"\1", body, flags=re.S)
    symbols = set()
    for line in body.splitlines():
        line = line.strip()
        if not line:
            continue
        row = re.fullmatch(r'\{\s*(?:"([^"]+)"|NULL),\s*(-?\d+|NULL),'
                           r'\s*([^,]+),\s*([^,]+?)\s*\},?', line)
        if not row:
            raise ValueError(f"Unexpected Xbox export row {line!r}")
        name, ordinal, function, tracker = row.groups()
        if not name and function == tracker == "NULL":
            return symbols
        if name:
            symbols.add(name)
        if ordinal not in ("NULL", "-1"):
            symbols.add("#" + ordinal)
    raise ValueError("Missing Xbox export table terminator")


def loader_tables():
    tables = {"NULL": set()}
    for path in (LOADER / "exports").glob("exports_*.cpp"):
        source = re.sub(r"/\*.*?\*/|//[^\n]*", "", path.read_text(), flags=re.S)
        for table, body in re.findall(r"Export\s+(export_\w+)\[\]\s*=\s*\{(.*?)\};", source, re.S):
            tables[table] = table_symbols(body)

    # DllLoaderContainer registers several DLL names against the same table.
    source = (LOADER / "DllLoaderContainer.cpp").read_text()
    registrations = re.findall(
        r'^DllLoader\s+\w+\("([^"]+)",\s*false,\s*true,\s*false,\s*(\w+)\);', source, re.M)
    if not registrations or len(registrations) != len(re.findall(r"^DllLoader\s+\w+\(", source, re.M)):
        raise ValueError("Unexpected Xodi system DLL registrations")
    for _, name in registrations:
        if name not in tables:
            raise ValueError(f"Missing Xodi export table {name}")
    return {dll.lower(): (table, tables[table]) for dll, table in registrations}


def imported_symbols(text):
    imports = {}
    if "DelayImport {" in text:
        raise ValueError("Delay-loaded imports require a separate audit")
    for dll, block in re.findall(r"^Import \{\s+Name: (\S+)(.*?)^\}", text, re.M | re.S):
        symbols = imports.setdefault(dll.lower(), set())
        for value in re.findall(r"^\s*Symbol: (.*)$", block, re.M):
            match = re.fullmatch(r"(\S*)\s+\((\d+)\)", value)
            if not match:
                raise ValueError(f"Unexpected import {value!r}")
            # For named imports the number is only a hint. Xodi uses strcmp.
            name, number = match.groups()
            symbols.add(name or "#" + number)
        if not symbols:
            raise ValueError(f"No import symbols for {dll}")
    if not imports or sum(map(len, imports.values())) != text.count("  Symbol:"):
        raise ValueError("Expected llvm-readobj --coff-imports output")
    return imports


def report(imports, exports):
    files = re.findall(r"^File: (.+)$", imports, re.M)
    if len(files) != 1 or files != re.findall(r"^File: (.+)$", exports, re.M):
        raise ValueError("Expected two llvm-readobj reports for the same DLL")
    imported = imported_symbols(imports)
    exported = set(re.findall(r"^Export \{\s+Ordinal: \d+\s+Name: (\S+)", exports, re.M))
    if not exported:
        raise ValueError("Expected llvm-readobj --coff-exports output")

    tables = loader_tables()
    rows, details = [], []
    missing_count = 0
    for dll, symbols in sorted(imported.items()):
        table, available = tables.get(dll, ("unregistered", set()))
        missing = symbols - available
        missing_count += len(missing)
        rows.append(f"| `{dll}` | `{table}` | {len(symbols)} | {len(missing)} |")
        if missing:
            details.extend(["", f"### Missing from `{dll}`", "", "```text", *sorted(missing), "```"])

    bindings = (ROOT.parent / "XBPythonDllSymbols.inc").read_text()
    required = set(re.findall(r"^PYTHON_(?:FUNCTION|DATA)\((\w+)\)", bindings, re.M))
    if not required:
        raise ValueError("No Xodi Python bindings found")
    required.add("Py_Version")
    gaps = required - exported
    total = sum(map(len, imported.values()))
    tls = []
    if re.search(r"TLSTableSize: 0x[1-9A-Fa-f]", imports):
        tls = [
            "", "## Thread-local storage", "",
            "This DLL has a PE TLS directory. The Xbox loader would also need to initialize "
            "static thread-local data for each thread. Matching imports alone cannot confirm "
            "that support.",
        ]
    return "\n".join([
        f"# Xbox loader audit for `{files[0]}`", "",
        "## DLL imports", "",
        f"Xodi's Xbox export tables lack **{missing_count} of {total}** static imports.", "",
        "| DLL | Xodi table | Imports | Missing |",
        "| --- | --- | ---: | ---: |", *rows, "",
        "The loader substitutes dummy functions for unresolved imports. A missing import may "
        "only affect specific code paths. This comparison checks names and ordinals. It cannot "
        "verify implementations, calling conventions or dynamic lookups.",
        *details, *tls, "",
        "## Xodi host bindings", "",
        f"**{len(gaps)} of {len(required)}** required exports are missing. "
        "The audit checks `Py_Version` and the symbols in `XBPythonDllSymbols.inc`.",
        *([""] + [f"- `{name}`" for name in sorted(gaps)] if gaps else []), "",
        "`python_load_dll` resolves the symbols in `XBPythonDllSymbols.inc`. "
        "The export list cannot verify that the DLL version matches the Xodi headers.", "",
    ])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("imports", type=Path, nargs="?", default=OUT / "imports.txt")
    parser.add_argument("exports", type=Path, nargs="?", default=OUT / "exports.txt")
    args = parser.parse_args()
    try:
        print(report(args.imports.read_text(), args.exports.read_text()), end="")
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
