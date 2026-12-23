/* Test runner: run_tests [ID prefix] */
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "test.h"

#define TIMEOUT_S   30u

int test_failures;

static int run_one(const test_case_t *t)
{
    int status;
    pid_t pid;

    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        alarm(TIMEOUT_S);
        t->run();
        fflush(stdout);
        _exit(test_failures != 0);
    }
    if (pid < 0 || waitpid(pid, &status, 0) != pid) {
        perror("fork");
        return 1;
    }
    if (WIFSIGNALED(status)) {
        printf("    killed by signal %d\n", WTERMSIG(status));
    }
    return !(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

int main(int argc, char **argv)
{
    const test_case_t *const suites[] = { SCHEDULER_TESTS, ELEVATOR_TESTS, SYSTEM_TESTS };
    const char *prefix = (argc > 1) ? argv[1] : "";
    int total = 0;
    int failed = 0;

    for (unsigned s = 0; s < sizeof suites / sizeof suites[0]; s++) {
        for (const test_case_t *t = suites[s]; t->id != NULL; t++) {
            int bad;

            if (strncmp(t->id, prefix, strlen(prefix)) != 0) {
                continue;
            }
            bad = run_one(t);
            printf("%s  %s  %s\n", bad ? "FAIL" : "PASS", t->id, t->title);
            total++;
            failed += bad;
        }
    }
    printf("\n%d tests, %d failed\n", total, failed);
    return failed != 0 || total == 0;
}
