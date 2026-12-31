import json
import os
import shutil
from collections import namedtuple
from pathlib import Path

import pytest

if not os.environ.get("CI"):
    pytest.exit("These tests replace OBS's settings and the installed plugin. They only run on a CI machine.", 2)

import machine
import obs as obs_module
import ui

REPOSITORY = Path(__file__).parents[2]


Leaks = namedtuple("Leaks", "first_start restart")


def package(variable):
    return Path(os.environ[variable]).resolve(strict=True)


@pytest.fixture(scope="session")
def new_package():
    """The package built from this commit"""
    return package("NEW_PACKAGE")


@pytest.fixture(scope="session")
def released_package():
    """The package of the latest published release"""
    return package("RELEASED_PACKAGE")


@pytest.fixture(scope="session")
def released_version(released_package):
    return released_package.name.removeprefix("replay-buffer-pro-").removesuffix(machine.PACKAGE_SUFFIX)


@pytest.fixture(scope="session")
def new_version():
    return json.loads((REPOSITORY / "buildspec.json").read_text(encoding="utf-8"))["version"]


@pytest.fixture(scope="session")
def repository():
    return REPOSITORY


@pytest.fixture(scope="session", autouse=True)
def leaks_without_plugin():
    """How many leaks OBS reports by itself, which is higher in the start that first goes online for OBS's own files"""
    machine.remove()
    obs_module.configure(machine.RECORDINGS)
    counts = []
    for _ in Leaks._fields:
        with obs_module.Obs() as obs:
            pass
        counts.append(obs.leaks())
    print("Leaks without the plugin:", counts)
    return Leaks(*counts)


@pytest.fixture
def recordings():
    shutil.rmtree(machine.RECORDINGS, ignore_errors=True)
    machine.RECORDINGS.mkdir(parents=True)
    return machine.RECORDINGS


@pytest.fixture(autouse=True)
def keep_obs_logs(request):
    def logs():
        return {*(obs_module.OBS_DATA / "logs").glob("*.txt"), *obs_module.CRASHES.glob("*.txt")}

    earlier = logs()
    yield
    ui.RESULTS.mkdir(exist_ok=True)
    for log in logs() - earlier:
        shutil.copyfile(log, ui.RESULTS / f"{request.node.name} {log.name}")


def pytest_terminal_summary(terminalreporter):
    """Lists the results on the run's page on GitHub"""
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if not summary:
        return
    rows = []
    for outcome in ("failed", "error", "skipped", "passed"):
        for report in terminalreporter.stats.get(outcome, []):
            name = report.nodeid.split("::")[-1].removeprefix("test_").replace("_", " ")
            seconds = f"{getattr(report, 'duration', 0):.0f} s"
            if outcome == "passed":
                detail = ""
            elif outcome == "skipped":
                detail = report.longrepr[2]
            else:
                detail = report.longreprtext.strip().splitlines()[-1]
            rows.append(f"| {outcome} | {name} | {seconds} | {detail.replace('|', '/')} |")
    with open(summary, "a", encoding="utf-8") as file:
        file.write(f"### {os.environ.get('TEST_NAME', 'OBS')}\n\n| Result | Test | Time | Detail |\n|---|---|---|---|\n")
        file.write("\n".join(rows) + "\n")
