#include <stdio.h>

// Different structure: recursion + no loops.
int fib(int n) {
  if (n <= 1) return n;
  return fib(n - 1) + fib(n - 2);
}

int main() {
  int n = 10;
  int ans = fib(n);
  printf("%d\n", ans);
  return 0;
}

