"""Build once in a scratch directory, then run all or selected suites."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("suites", nargs="*", help="http uploads cgi configuration valgrind")
    parser.add_argument("--full-timeouts", action="store_true", help="use real 60/120 second CGI limits")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as directory:
        build = Path(directory)
        for folder in ("include", "src"):
            shutil.copytree(root / folder, build / folder)
        shutil.copy(root / "Makefile", build)
        if not args.full_timeouts:
            # Exercise the same code paths quickly in this disposable build only.
            constants = build / "include/server/constants.hpp"
            text = constants.read_text()
            for key, old, new in (("CGI_TIMEOUT", 60, 2), ("CGI_MAX_RUNTIME", 120, 4)):
                line = f"#define {key} {old}"
                if line not in text:
                    parser.error(f"Update test overrides for {key}")
                text = text.replace(line, f"#define {key} {new}")
            constants.write_text(text)
        subprocess.run(["make", "-sj4", "CXXFLAGS=-Wall -Wextra -Werror -std=c++2b -g -O0"],
                       cwd=build, check=True)
        os.environ["WEBSERV_TEST_BINARY"] = str(build / "webserv")
        os.environ["WEBSERV_FULL_TIMEOUTS"] = str(int(args.full_timeouts))
        loader = unittest.defaultTestLoader
        if args.suites:
            suite = loader.loadTestsFromNames(["test_" + name for name in args.suites])
        else:
            suite = loader.discover(str(root / "tests"))
        result = unittest.TextTestRunner(verbosity=2).run(suite)
        raise SystemExit(0 if result.wasSuccessful() else 1)
