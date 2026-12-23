#define _POSIX_C_SOURCE 200809L

#include "scheduler.h"
#include "graph.h"

#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

static bool start_job(Job *job) {
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return false;
    }

    if (pid == 0) {
        if (setpgid(0, 0) == -1)
            _exit(126);

        execl("/bin/sh", "sh", "-c", job->command, (char *)NULL);

        _exit(127);
    }

    job->pid = pid;
    job->state = RUNNING;

    if (setpgid(pid, pid) == -1 && errno != EACCES && errno != ESRCH) {
        perror("setpgid");
        return false;
    }

    printf("[START] Job %d (PID: %ld)\n", job->id, (long)pid);

    fflush(stdout);

    return true;
}

static Job *find_job_by_pid(Config *config, pid_t pid) {
    for (size_t i = 0; i < config->job_count; i++) {
        Job *job = &config->jobs[i];

        if (job->state == RUNNING && job->pid == pid)
            return job;
    }

    return NULL;
}

static void cancel_running_jobs(Config *config) {
    for (size_t i = 0; i < config->job_count; i++) {
        Job *job = &config->jobs[i];

        if (job->state == RUNNING) {
            kill(-job->pid, SIGKILL);
            kill(job->pid, SIGKILL);
        }
    }

    for (size_t i = 0; i < config->job_count; i++) {
        Job *job = &config->jobs[i];

        if (job->state != RUNNING)
            continue;

        int status;

        while (waitpid(job->pid, &status, 0) == -1) {
            if (errno != EINTR)
                break;
        }

        job->state = FAILED;

        printf("[CANCELLED] Job %d\n", job->id);
    }
}

static bool finish_job(Config *config, pid_t pid, int status, size_t *running, size_t *completed) {
    Job *job = find_job_by_pid(config, pid);

    if (job == NULL)
        return false;

    (*running)--;

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        job->state = FAILED;

        fprintf(stderr, "[FAILED] Job %d\n", job->id);

        return false;
    }

    job->state = COMPLETED;
    (*completed)++;

    printf("[DONE] Job %d\n", job->id);

    if (job->barrier_index != -1) {
        Barrier *barrier = &config->barriers[job->barrier_index];

        barrier->completed++;

        if (barrier->completed == barrier->total)
            printf("[BARRIER] %s completed\n", barrier->name);
    }

    fflush(stdout);

    return true;
}

bool run_scheduler(Config *config) {
    size_t running = 0;
    size_t completed = 0;

    while (completed < config->job_count) {
        while (running > 0) {
            int status;
            pid_t pid = waitpid(-1, &status, WNOHANG);

            if (pid == 0)
                break;

            if (pid == -1) {
                if (errno == EINTR)
                    continue;

                perror("waitpid");
                cancel_running_jobs(config);
                return false;
            }

            if (!finish_job(config, pid, status, &running, &completed)) {
                cancel_running_jobs(config);
                return false;
            }
        }

        if (completed == config->job_count)
            break;

        for (size_t i = 0; i < config->job_count; i++) {
            if (running >= config->max_parallel)
                break;

            if (!job_is_ready(config, i))
                continue;

            if (!start_job(&config->jobs[i])) {
                cancel_running_jobs(config);
                return false;
            }

            running++;
        }

        if (running == 0) {
            fprintf(stderr, "Scheduler deadlock detected\n");
            return false;
        }

        int status;
        pid_t pid;

        do {
            pid = waitpid(-1, &status, 0);
        } while (pid == -1 && errno == EINTR);

        if (pid == -1) {
            perror("waitpid");
            cancel_running_jobs(config);
            return false;
        }

        if (!finish_job(config, pid, status, &running, &completed)) {
            cancel_running_jobs(config);
            return false;
        }
    }

    return true;
}