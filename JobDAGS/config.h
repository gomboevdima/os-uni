#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#define MAX_JOBS 64
#define MAX_BARRIERS 32
#define MAX_COMMAND 512
#define MAX_NAME 64

typedef enum {
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED
} JobState;

typedef struct {
    int id;
    char command[MAX_COMMAND];

    int dependencies[MAX_JOBS];
    size_t dependency_count;

    int barrier_index;

    pid_t pid;
    JobState state;
} Job;

typedef struct {
    char name[MAX_NAME];
    size_t total;
    size_t completed;
} Barrier;

typedef struct {
    Job jobs[MAX_JOBS];
    size_t job_count;

    Barrier barriers[MAX_BARRIERS];
    size_t barrier_count;

    size_t max_parallel;
} Config;

bool load_config(const char *filename, Config *config);

#endif
