#!/bin/bash
# Check that every strategy gives the right answer. Run with: make test

MPIRUN=${MPIRUN:-mpirun --oversubscribe}
failed=0

# check <processes> <expected "found,tried"> <program> <arguments...>
check() {
    local np=$1 expected=$2
    shift 2
    local out
    out=$($MPIRUN -np "$np" ./"$@" 2>&1 | tail -1)
    if [[ "$out" == *,$expected,* ]]; then
        echo "ok    np=$np $*"
    else
        echo "FAIL  np=$np $* (expected $expected, got: $out)"
        failed=1
    fi
}

for program in "$@"; do
    # No match: every password is tried exactly once, and the program still stops.
    for np in 1 2 3 4; do
        check $np "-1,9025"   $program 2
        check $np "-1,857375" $program 3
    done
    check 8 "-1,95" $program 1

    # The password is found, no matter which rank owns it.
    for number in 0 1 7 12345 857374; do
        for np in 1 2 4 5; do
            check $np "$number,*" $program 3 $number
        done
    done
    check 8 "5,*" $program 1 5
done

[ $failed = 0 ] && echo "All tests passed"
exit $failed
