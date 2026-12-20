"""Benchmarks of reading and using grids stored in different file formats.

For each of the file kinds

* ``GRID``
* ``EGRID``
* ``GRDECL`` with a sparse ZCORN (long ``N*c`` runs, as for a flat grid)
* ``GRDECL`` with a ZCORN where ``N*c`` is used a little, but not enough to
  compress much
* ``GRDECL`` with a ZCORN where ``N*c`` is not used at all

the following operations are benchmarked:

* reading the grid,
* ``find_cell`` for a set of points,
* iterating over every cell calling ``cell_volume``.

The wall time is measured by pytest-benchmark. The peak memory is measured in
a fresh child process (running this file as a script) and attached to the
benchmark as ``extra_info["peak_memory_mib"]``; it is also printed in a table
at the end of the test session. For "read" it is the peak growth of resident
memory while reading the grid; for the other operations it is the peak growth
while performing the operation on an already loaded grid. Measuring the peak
requires Linux (/proc/self/clear_refs).

Run with, e.g.:

    pytest tests/rd_tests/test_grid_benchmark.py --benchmark-only \
        --benchmark-json=grid_benchmark.json
"""

import itertools
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest
from resdata.grid import Grid

NX, NY, NZ = 60, 60, 20
DX, DY, DZ = 100.0, 100.0, 10.0
N_FIND_CELL_POINTS = 2000

FILE_KINDS = [
    "GRID",
    "EGRID",
    "GRDECL_sparse",
    "GRDECL_partial_compression",
    "GRDECL_uncompressed",
]


def _format_values(values, compress):
    tokens = [f"{v:.4f}".rstrip("0").rstrip(".") for v in values]
    if not compress:
        return tokens
    out = []
    for token, group in itertools.groupby(tokens):
        n = sum(1 for _ in group)
        out.append(f"{n}*{token}" if n > 1 else token)
    return out


def _write_keyword(f, name, tokens):
    f.write(f"{name}\n")
    for start in range(0, len(tokens), 8):
        f.write(" ".join(tokens[start : start + 8]) + "\n")
    f.write("/\n")


def _zcorn_values(jitter, repeat_probability):
    """ZCORN values in file order (i fastest, then j, then top/bottom, then k)"""
    rng = np.random.default_rng(42)
    levels = np.arange(NZ + 1, dtype=float) * DZ
    z = np.empty((NZ, 2, NY, 2, NX, 2))
    for k in range(NZ):
        z[k, 0] = levels[k]
        z[k, 1] = levels[k + 1]
    z = z.reshape(-1)
    if jitter:
        z = z + rng.uniform(0.0, jitter, size=z.shape)
        repeated = rng.uniform(size=z.shape) < repeat_probability
        # An entry that repeats its predecessor will be part of an N*c run
        for i in np.flatnonzero(repeated):
            if i > 0:
                z[i] = z[i - 1]
    return z


def _write_grdecl(path, jitter, repeat_probability, compress):
    x, y = np.meshgrid(np.arange(NX + 1) * DX, np.arange(NY + 1) * DY)
    ztop, zbot = 0.0, NZ * DZ
    coord = np.stack(
        [x, y, np.full_like(x, ztop), x, y, np.full_like(x, zbot)], axis=-1
    ).reshape(-1)
    with open(path, "w") as f:
        f.write("SPECGRID\n")
        f.write(f" {NX} {NY} {NZ} 1 F /\n")
        _write_keyword(f, "COORD", _format_values(coord, compress=False))
        _write_keyword(
            f,
            "ZCORN",
            _format_values(_zcorn_values(jitter, repeat_probability), compress),
        )
        _write_keyword(f, "ACTNUM", _format_values(np.ones(NX * NY * NZ), compress))


def _load(path):
    if str(path).endswith(".GRDECL"):
        return Grid.load_from_grdecl(str(path))
    return Grid(str(path))


def _find_cells(grid, points):
    for x, y, z in points:
        assert grid.find_cell(x, y, z) is not None


def _iterate_volumes(grid):
    return sum(grid.cell_volume(global_index=i) for i in range(len(grid)))


def _points():
    # Cell centers are inside their cell also when ZCORN is jittered
    rng = np.random.default_rng(1)
    ijk = rng.integers(0, [NX, NY, NZ], size=(N_FIND_CELL_POINTS, 3))
    centers = (ijk + 0.5) * [DX, DY, DZ]
    return [tuple(float(c) for c in p) for p in centers]


OPERATIONS = {
    "read": lambda path, grid: _load(path),
    "find_cell": lambda path, grid: _find_cells(grid, _points()),
    "cell_volume": lambda path, grid: _iterate_volumes(grid),
}


def _proc_status_kib(field):
    with open("/proc/self/status") as f:
        for line in f:
            if line.startswith(field + ":"):
                return int(line.split()[1])
    raise RuntimeError(f"{field} not found in /proc/self/status")


def _measure_peak_growth_mib(operation, path):
    grid = None if operation == "read" else _load(path)
    # Resets the peak resident set size (VmHWM) to the current size
    with open("/proc/self/clear_refs", "w") as f:
        f.write("5")
    before = _proc_status_kib("VmRSS")
    OPERATIONS[operation](path, grid)
    return (_proc_status_kib("VmHWM") - before) / 1024.0


@pytest.fixture(scope="module")
def grid_files(tmp_path_factory):
    directory = tmp_path_factory.mktemp("grid_benchmark")
    files = {
        "GRDECL_sparse": directory / "SPARSE.GRDECL",
        "GRDECL_partial_compression": directory / "PARTIAL.GRDECL",
        "GRDECL_uncompressed": directory / "UNCOMPRESSED.GRDECL",
        "EGRID": directory / "CASE.EGRID",
        "GRID": directory / "CASE.GRID",
    }
    _write_grdecl(
        files["GRDECL_sparse"], jitter=0.0, repeat_probability=0.0, compress=True
    )
    _write_grdecl(
        files["GRDECL_partial_compression"],
        jitter=0.5,
        repeat_probability=0.15,
        compress=True,
    )
    _write_grdecl(
        files["GRDECL_uncompressed"], jitter=0.5, repeat_probability=0.0, compress=False
    )
    grid = _load(files["GRDECL_uncompressed"])
    grid.save_EGRID(str(files["EGRID"]))
    grid.save_GRID(str(files["GRID"]))
    return files


@pytest.fixture(scope="module", autouse=True)
def memory_report(request):
    rows = []
    yield rows
    reporter = request.config.pluginmanager.get_plugin("terminalreporter")
    if reporter is None or not rows:
        return
    reporter.write_sep("-", "grid benchmark peak memory growth (MiB)")
    for kind, operation, peak in sorted(rows):
        reporter.write_line(f"{kind:28} {operation:12} {peak:9.1f}")


def _benchmark(benchmark, memory_report, grid_files, kind, operation):
    if not sys.platform.startswith("linux"):
        pytest.skip("Peak memory measurement requires Linux")
    path = grid_files[kind]
    grid = None if operation == "read" else _load(path)
    benchmark.extra_info["file_size_mib"] = path.stat().st_size / 1024**2
    benchmark(OPERATIONS[operation], path, grid)

    child = subprocess.run(
        [sys.executable, str(Path(__file__).resolve()), operation, str(path)],
        capture_output=True,
        text=True,
        check=True,
    )
    peak = json.loads(child.stdout.splitlines()[-1])["peak_memory_mib"]
    benchmark.extra_info["peak_memory_mib"] = peak
    memory_report.append((kind, operation, peak))


@pytest.mark.parametrize("kind", FILE_KINDS)
def test_that_reading_a_grid_can_be_benchmarked(
    benchmark, memory_report, grid_files, kind
):
    _benchmark(benchmark, memory_report, grid_files, kind, "read")


@pytest.mark.parametrize("kind", FILE_KINDS)
def test_that_find_cell_can_be_benchmarked(benchmark, memory_report, grid_files, kind):
    _benchmark(benchmark, memory_report, grid_files, kind, "find_cell")


@pytest.mark.parametrize("kind", FILE_KINDS)
def test_that_cell_volume_over_all_cells_can_be_benchmarked(
    benchmark, memory_report, grid_files, kind
):
    _benchmark(benchmark, memory_report, grid_files, kind, "cell_volume")


if __name__ == "__main__":
    print(
        json.dumps(
            {"peak_memory_mib": _measure_peak_growth_mib(sys.argv[1], sys.argv[2])}
        )
    )
