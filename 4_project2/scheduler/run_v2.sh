#!/bin/bash
set -e

echo "=== Phase 2: FCFS (N=4) on workload.txt ==="
./scheduler_v2 FCFS 4 workload.txt | tee out_v2_fcfs_n4_workload.txt

echo ""
echo "=== Phase 2: BF (N=4) on workload.txt ==="
./scheduler_v2 BF 4 workload.txt | tee out_v2_bf_n4_workload.txt

echo ""
echo "=== Phase 2: FCFS (N=6) on workload.txt ==="
./scheduler_v2 FCFS 6 workload.txt | tee out_v2_fcfs_n6_workload.txt

echo ""
echo "=== Phase 2: BF (N=6) on workload.txt ==="
./scheduler_v2 BF 6 workload.txt | tee out_v2_bf_n6_workload.txt

echo ""
echo "=== Phase 2: FCFS (N=4) on hol_blocking.txt ==="
./scheduler_v2 FCFS 4 hol_blocking.txt | tee out_v2_fcfs_n4_hol.txt

echo ""
echo "=== Phase 2: BF (N=4) on hol_blocking.txt ==="
./scheduler_v2 BF 4 hol_blocking.txt | tee out_v2_bf_n4_hol.txt

echo ""
echo "=== Phase 2: Edge case validation ==="
./scheduler_v2 FCFS 4 invalid_exceed.txt || echo "(Expected error: requested_cpus > N)"
./scheduler_v2 BF 4 invalid_zero.txt || echo "(Expected error: requested_cpus <= 0)"
./scheduler_v2 UNKNOWN 4 workload.txt || echo "(Expected error: unimplemented policy)"
