#!/usr/bin/env python3
"""Measures the line coverage of the tests and prints a report.

Configures and builds an instrumented build tree (CXXG_COVERAGE, Clang only),
runs the tests with ctest and reads the profiles with llvm-profdata and
llvm-cov. Prints the coverage per directory, or per file with --files, and
writes an HTML report next to the profiles.

Examples, from the repository root:

  .venv/bin/python tools/coverage.py
  .venv/bin/python tools/coverage.py -R '(unit|integration)test_rogue' games/rogue/src/UI --files

On Linux, pick Clang for the first configure: CC=clang CXX=clang++. Set
LLVM_PROFDATA and LLVM_COV if the LLVM tools are not found. With several
test binaries llvm-cov may warn about functions with mismatched data: the
same function name in two binaries, e.g. a test helper. It is harmless.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXCLUDED_DIRS = ("third-party", "test")


def run(cmd, **kwargs):
    cmd = [str(c) for c in cmd]
    shown = cmd if len(cmd) <= 12 else cmd[:4] + ["..."]
    print("+", " ".join(shown), file=sys.stderr)
    return subprocess.run(cmd, check=True, **kwargs)


def find_llvm_tool(name, build_dir):
    env = os.environ.get(name.upper().replace("-", "_"))
    if env:
        return env
    if sys.platform == "darwin" and shutil.which("xcrun"):
        found = subprocess.run(
            ["xcrun", "--find", name], capture_output=True, text=True
        )
        if found.returncode == 0:
            return found.stdout.strip()
    # Prefer the tool next to the compiler, its profile format matches
    candidates = []
    compiler = read_cache_value(build_dir, "CMAKE_CXX_COMPILER")
    if compiler:
        compiler = Path(compiler).resolve()
        candidates.append(compiler.parent / name)
        version = compiler.name.rpartition("-")[2]
        if version.isdigit():
            candidates.append(compiler.parent / f"{name}-{version}")
    for candidate in candidates:
        if candidate.is_file():
            return str(candidate)
    found = shutil.which(name)
    if found:
        return found
    sys.exit(f"error: {name} not found, set {name.upper().replace('-', '_')}")


def find_cmake_tool(name, python):
    """Prefers cmake and ctest of the Python environment, e.g. .venv."""
    candidate = Path(python).parent / name
    if candidate.is_file():
        return str(candidate)
    found = shutil.which(name)
    if not found:
        sys.exit(f"error: {name} not found")
    return found


def read_cache_value(build_dir, key):
    cache = build_dir / "CMakeCache.txt"
    if not cache.is_file():
        return None
    for line in cache.read_text().splitlines():
        if line.startswith(key + ":"):
            return line.partition("=")[2]
    return None


def configure_and_build(build_dir, python):
    cmake = find_cmake_tool("cmake", python)
    cmd = [
        cmake, "-S", ROOT, "-B", build_dir,
        "-DCXXG_COVERAGE=ON", "-DBUILD_TESTS=ON", "-DCMAKE_BUILD_TYPE=Debug",
        f"-DPYTHON_EXECUTABLE={python}",
    ]
    if not (build_dir / "CMakeCache.txt").exists() and shutil.which("ninja"):
        cmd += ["-G", "Ninja"]
    run(cmd)
    run([cmake, "--build", build_dir])


def test_binaries(ctest, build_dir, test_regex):
    """Returns the binaries of the build tree that the selected tests run."""
    cmd = [ctest, "--show-only=json-v1"]
    if test_regex:
        cmd += ["-R", test_regex]
    out = subprocess.run(
        cmd, cwd=build_dir, check=True, capture_output=True, text=True
    ).stdout
    binaries = []
    for test in json.loads(out)["tests"]:
        command = test.get("command") or []
        if not command:
            continue
        binary = Path(command[0]).resolve()
        if binary.is_relative_to(build_dir) and binary not in binaries:
            binaries.append(binary)
    return binaries


def run_tests(ctest, build_dir, profile_dir, test_regex):
    shutil.rmtree(profile_dir, ignore_errors=True)
    profile_dir.mkdir(parents=True)
    env = dict(os.environ, LLVM_PROFILE_FILE=str(profile_dir / "%m-%p.profraw"))
    cmd = [ctest, "--output-on-failure"]
    if test_regex:
        cmd += ["-R", test_regex]
    # Report the coverage even if a test fails, but say so
    result = subprocess.run(cmd, cwd=build_dir, env=env)
    return result.returncode == 0


def ignore_regex(build_dir):
    dirs = [str(ROOT / d) for d in EXCLUDED_DIRS] + [str(build_dir)]
    return "|".join(f"^{d}/" for d in dirs)


def directory_coverage(llvm_cov, objects, profdata, build_dir, paths):
    """Returns {directory: (covered lines, lines)} and the total of both."""
    out = subprocess.run(
        [llvm_cov, "export", "-summary-only", f"-instr-profile={profdata}",
         f"-ignore-filename-regex={ignore_regex(build_dir)}", *objects, *paths],
        check=True, capture_output=True, text=True,
    ).stdout
    lines = defaultdict(lambda: [0, 0])
    for file in json.loads(out)["data"][0]["files"]:
        name = Path(file["filename"])
        if name.is_relative_to(ROOT):
            name = name.relative_to(ROOT)
        summary = file["summary"]["lines"]
        lines[str(name.parent)][0] += summary["covered"]
        lines[str(name.parent)][1] += summary["count"]
    total = (sum(c for c, _ in lines.values()), sum(n for _, n in lines.values()))
    return dict(sorted(lines.items())), total


def percent(covered, count):
    return 100.0 * covered / count if count else 100.0


def print_directory_summary(lines, total):
    def row(name, covered, count):
        return (f"{name:<50} {count:>7} {count - covered:>7} "
                f"{percent(covered, count):>7.1f}%")

    print(f"{'Directory':<50} {'Lines':>7} {'Missed':>7} {'Cover':>8}")
    for name, (covered, count) in lines.items():
        print(row(name, covered, count))
    print(row("TOTAL", *total))


def write_markdown_summary(path, lines, total):
    """Appends the table to path, e.g. GitHub's $GITHUB_STEP_SUMMARY."""
    def row(name, covered, count):
        return (f"| {name} | {count} | {count - covered} | "
                f"{percent(covered, count):.1f}% |\n")

    with open(path, "a") as out:
        out.write(f"### Line coverage: {percent(*total):.1f}%\n\n")
        out.write("| Directory | Lines | Missed | Cover |\n")
        out.write("| --- | ---: | ---: | ---: |\n")
        for name, (covered, count) in lines.items():
            out.write(row(f"`{name}`", covered, count))
        out.write(row("**Total**", *total))


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "paths", nargs="*",
        help="Source files or directories to report on, default: all but "
        "third-party and test",
    )
    parser.add_argument(
        "-B", "--build-dir", type=Path, default=ROOT / "build-coverage",
        help="Instrumented build tree, default: build-coverage",
    )
    parser.add_argument("-R", "--tests", help="Run only tests matching regex")
    parser.add_argument(
        "--files", action="store_true", help="Report per file, not per directory"
    )
    parser.add_argument(
        "--summary", type=Path,
        help="Also append the coverage per directory to this file as Markdown",
    )
    parser.add_argument(
        "--no-build", action="store_true", help="Run the tests without building"
    )
    parser.add_argument(
        "--python", default=sys.executable,
        help="Python for the build and the tests, default: this one",
    )
    args = parser.parse_args()

    build_dir = args.build_dir.resolve()
    coverage_dir = build_dir / "coverage"
    paths = [str(Path(p).resolve()) for p in args.paths]

    if not args.no_build:
        configure_and_build(build_dir, args.python)
    ctest = find_cmake_tool("ctest", args.python)
    passed = run_tests(ctest, build_dir, coverage_dir / "profiles", args.tests)

    llvm_profdata = find_llvm_tool("llvm-profdata", build_dir)
    llvm_cov = find_llvm_tool("llvm-cov", build_dir)
    profiles = sorted((coverage_dir / "profiles").glob("*.profraw"))
    if not profiles:
        sys.exit("error: the tests wrote no profiles, is CXXG_COVERAGE on?")
    profdata = coverage_dir / "tests.profdata"
    run([llvm_profdata, "merge", "-sparse", *profiles, "-o", profdata])

    binaries = test_binaries(ctest, build_dir, args.tests)
    objects = [str(binaries[0])] + [f"-object={b}" for b in binaries[1:]]
    html_dir = coverage_dir / "html"
    run([
        llvm_cov, "show", "-format=html", f"-output-dir={html_dir}",
        f"-instr-profile={profdata}",
        f"-ignore-filename-regex={ignore_regex(build_dir)}", *objects, *paths,
    ], stdout=subprocess.DEVNULL)

    lines, total = directory_coverage(
        llvm_cov, objects, profdata, build_dir, paths
    )
    if args.summary:
        write_markdown_summary(args.summary, lines, total)

    print()
    if args.files:
        sys.stdout.flush()
        subprocess.run([
            llvm_cov, "report", f"-instr-profile={profdata}",
            f"-ignore-filename-regex={ignore_regex(build_dir)}", *objects,
            *paths,
        ], check=True)
    else:
        print_directory_summary(lines, total)
    print(f"\nHTML report: {html_dir / 'index.html'}")
    if not passed:
        print("warning: some tests failed, the coverage is incomplete",
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
