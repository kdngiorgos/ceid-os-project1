#!/bin/bash
set -e

echo "=== MLFQ q=500ms on mlfq_mixed.txt ==="
./scheduler_v1 MLFQ 500 mlfq_mixed.txt | tee out_v1_mlfq500_mixed.txt

echo ""
echo "=== MLFQ q=1000ms on mlfq_mixed.txt ==="
./scheduler_v1 MLFQ 1000 mlfq_mixed.txt | tee out_v1_mlfq1000_mixed.txt

echo ""
echo "=== MLFQ q=1000ms on reverse.txt ==="
./scheduler_v1 MLFQ 1000 reverse.txt | tee out_v1_mlfq1000_reverse.txt

echo ""
echo "=== MLFQ q=2000ms on reverse.txt ==="
./scheduler_v1 MLFQ 2000 reverse.txt | tee out_v1_mlfq2000_reverse.txt

echo ""
echo "=== MLFQ q=1000ms on homogeneous.txt ==="
./scheduler_v1 MLFQ 1000 homogeneous.txt | tee out_v1_mlfq1000_homogeneous.txt
