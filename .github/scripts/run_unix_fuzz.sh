#!/usr/bin/env bash
# Copyright (C) 2026 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

fuzzer=$1
output_dir=$2
timeout=$3
worker_count=$(nproc)
pids=()

cleanup() {
  for pid in "${pids[@]}"; do
    kill "$pid" 2>/dev/null || true
  done
  wait || true
}

trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

echo "Starting ${worker_count} fuzz workers (${timeout}s each)"

for ((worker = 0; worker < worker_count; worker++)); do
  worker_dir="${output_dir}/worker-${worker}"
  mkdir -p "$worker_dir"
  BINARYEN_CORES=1 "$fuzzer" "$worker_dir" --exit-on-first-error --timeout "$timeout" \
    > >(sed -u "s/^/[worker-${worker}] /" | tee "${worker_dir}/log") 2>&1 &
  pids+=("$!")
done

while ((${#pids[@]})); do
  for index in "${!pids[@]}"; do
    pid=${pids[index]}
    if kill -0 "$pid" 2>/dev/null; then
      continue
    fi
    if wait "$pid"; then
      unset 'pids[index]'
    else
      status=$?
      echo "Fuzz worker PID ${pid} failed with exit code ${status}" >&2
      exit "$status"
    fi
  done
  if ((${#pids[@]})); then
    sleep 1
  fi
done
