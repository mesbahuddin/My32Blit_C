/* Linked with each real _sbrk implementation for ARM CPU boundary tests. */
int memory_test_errno;
int *__errno(void) { return &memory_test_errno; }
