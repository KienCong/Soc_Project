/* Minimal test framework. Every test runs in its own process, so the firmware
 * always starts from its reset state. */
#ifndef TEST_H
#define TEST_H

#include <stdio.h>

typedef struct {
    const char *id;
    const char *title;
    void (*run)(void);
} test_case_t;

extern int test_failures;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            test_failures++; \
            printf("    %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

#define CHECK_EQ(actual, expected) \
    do { \
        long a_ = (long)(actual), e_ = (long)(expected); \
        if (a_ != e_) { \
            test_failures++; \
            printf("    %s:%d: %s is %ld, expected %ld\n", \
                   __FILE__, __LINE__, #actual, a_, e_); \
        } \
    } while (0)

/* Terminated by an entry with id = NULL */
extern const test_case_t SCHEDULER_TESTS[];
extern const test_case_t ELEVATOR_TESTS[];
extern const test_case_t SYSTEM_TESTS[];

#endif
