# RAID 5 Baseline for Cuckoo

This repository contains the trace-driven RAID 5 baseline simulator used in the Cuckoo evaluation. It replays block I/O requests and reports read and write response times, cache statistics, and other SSD metrics.

- [`code/`](code/) contains the simulator source code, `Makefile`, configuration file (`page.parameters`), and Python scripts.
- [`traces/`](traces/) contains the eight I/O traces used in the experiments. Each `.csv` file contains whitespace-separated requests without a header.

## Quick start

Use Linux with GCC and GNU Make. On Ubuntu, install the build tools with `sudo apt install build-essential` if needed. The commands below were tested on Ubuntu 22.04.

Start in the repository root, where `code/` and `traces/` are located.

```bash
cd code
make all
./ssd 1 ./././../traces/108.csv 4
```

Run the simulator from `code/` so it can find `page.parameters` and `result/`. The first argument is the replay setting. Leave it at `1` for the baseline. The last argument is the DRAM capacity divisor. With the default 128 MiB configuration, `4` sets the per-SSD capacity parameter to 32 MiB.

**Keep the `./././../traces/` prefix when changing the trace.** The current [filename parser](code/initialize.c) takes the trace name after the fifth `/`. The extra `./` segments keep the output name independent of where you cloned the repository. To try another workload, replace only `108.csv` with a filename such as `1617_0.csv`.

## Check the results

A successful run prints `the simulation is completed!`. From `code/`, inspect the summary for the example run with

```bash
grep -E '^(read|write) request average response time:|^buffer hit rate:' result/108-32.dat
```

The simulator writes summary statistics to `code/result/*.dat` and per-request records to `code/ex.out`. Each run overwrites `ex.out` and the fixed tail-latency file `code/result/tail/57.csv`. Save these files before starting another run if you need them.

## Replay all traces

From `code/`, run the following Bash loop to replay all eight workloads using the same configuration.

```bash
for trace in ./././../traces/*.csv; do
    ./ssd 1 "$trace" 4 || break
done
```

The loop uses the bundled traces directly. If you prefer `python3 auto_excute.py`, first replace the machine-specific paths in its `arg` list with the bundled trace paths shown above.
