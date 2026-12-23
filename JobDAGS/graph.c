#include "graph.h"
#include <stdio.h>

static bool has_start_and_end(const Config *config) {
    bool has_start = false;
    bool has_end = false;

    bool has_outgoing[MAX_JOBS] = {false};

    for (size_t i = 0; i < config->job_count; i++) {
        const Job *job = &config->jobs[i];

        if (job->dependency_count == 0) {
            has_start = true;
        }

        for (size_t j = 0; j < job->dependency_count; j++) {
            int index = job->dependencies[j];
            has_outgoing[index] = true;
        }
    }

    for (size_t i = 0; i < config->job_count; i++) {
        if (!has_outgoing[i]) {
            has_end = true;
        }
    }

    return has_start && has_end;
}

static void dfs(const Config *config, int vertex, bool visited[]) {
    visited[vertex] = true;
    const Job *job = &config->jobs[vertex];

    for (size_t j = 0; j < job->dependency_count; j++) {
        int index = job->dependencies[j];

        if (!visited[index])
            dfs(config, index, visited);
    }

    for (size_t i = 0; i < config->job_count; i++) {
        const Job *other = &config->jobs[i];

        for (size_t j = 0; j < other->dependency_count; j++) {
            if (other->dependencies[j] == vertex && !visited[i])
                dfs(config, (int)i, visited);
        }
    }
}

static bool is_connected(const Config *config) {
    if (config->job_count == 0)
        return false;

    bool visited[MAX_JOBS] = {false};

    dfs(config, 0, visited);

    for (size_t i = 0; i < config->job_count; i++) {
        if (!visited[i])
            return false;
    }

    return true;
}

static bool has_cycle(const Config *config) {
    size_t indegree[MAX_JOBS] = {0};

    int queue[MAX_JOBS];
    size_t head = 0;
    size_t tail = 0;

    for (size_t i = 0; i < config->job_count; i++) {
        indegree[i] = config->jobs[i].dependency_count;

        if (indegree[i] == 0)
            queue[tail++] = (int)i;
    }

    size_t processed = 0;

    while (head < tail) {
        int vertex = queue[head++];
        processed++;

        for (size_t i = 0; i < config->job_count; i++) {
            const Job *job = &config->jobs[i];

            for (size_t j = 0; j < job->dependency_count; j++) {
                if (job->dependencies[j] == vertex) {
                    indegree[i]--;

                    if (indegree[i] == 0)
                        queue[tail++] = (int)i;
                }
            }
        }
    }

    return processed != config->job_count;
}

bool job_is_ready(const Config *config, size_t index) {
    const Job *job = &config->jobs[index];

    if (job->state != PENDING)
        return false;

    for (size_t j = 0; j < job->dependency_count; j++) {
        const Job *dependency = &config->jobs[job->dependencies[j]];

        if (dependency->state != COMPLETED)
            return false;

        if (dependency->barrier_index != -1) {
            const Barrier *barrier = &config->barriers[dependency->barrier_index];

            if (barrier->completed != barrier->total)
                return false;
        }
    }

    return true;
}

static bool validate_barriers(const Config *config) {
    Config simulation = *config;

    size_t completed = 0;

    while (completed < simulation.job_count) {
        bool progress = false;

        for (size_t i = 0; i < simulation.job_count; i++) {
            if (!job_is_ready(&simulation, i))
                continue;

            Job *job = &simulation.jobs[i];

            job->state = COMPLETED;
            completed++;
            progress = true;

            if (job->barrier_index != -1)
                simulation.barriers[job->barrier_index].completed++;
        }

        if (!progress)
            return false;
    }

    return true;
}

bool validate_graph(const Config *config) {
    if (!has_start_and_end(config)) {
        fprintf(stderr, "Graph has no start or end jobs\n");
        return false;
    }

    if (!is_connected(config)) {
        fprintf(stderr, "Graph is disconnected\n");
        return false;
    }

    if (has_cycle(config)) {
        fprintf(stderr, "Graph contains a cycle\n");
        return false;
    }

    if (!validate_barriers(config)) {
        fprintf(stderr, "Barrier deadlock detected\n");
        return false;
    }

    return true;
}