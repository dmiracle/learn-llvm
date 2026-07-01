// Control flow: an if/else and a loop. Compare the -O0 IR (values pass through
// stack memory, no phi) with the -O1 IR (clean SSA with phi nodes).

int max(int a, int b) {
    if (a > b)
        return a;
    else
        return b;
}

int sum_to(int n) {
    int total = 0;
    for (int i = 0; i < n; i++)
        total += i;
    return total;
}
