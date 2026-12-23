#include "config.h"

#include <cjson/cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

static char *read_file(const char *filename) {
    int fd = open(filename, O_RDONLY);

    if (fd == -1) {
        return NULL;
    }

    off_t length = lseek(fd, 0, SEEK_END);

    if (length == -1 || length > 1024 * 1024) {
        close(fd);
        return NULL;
    }

    if (lseek(fd, 0, SEEK_SET) == -1) {
        close(fd);
        return NULL;
    }

    char *buffer = malloc((size_t)length + 1);

    if (buffer == NULL) {
        close(fd);
        return NULL;
    }

    size_t total = 0;

    while (total < (size_t)length) {
        ssize_t bytes = read(fd, buffer + total, (size_t)length - total);

        if (bytes == -1 && errno == EINTR)
            continue;

        if (bytes <= 0) {
            free(buffer);
            close(fd);
            return NULL;
        }

        total += (size_t)bytes;
    }

    buffer[total] = '\0';

    close(fd);

    return buffer;
}

static int find_job(const Config *config, int id) {
    for (size_t i = 0; i < config->job_count; i++) {
        if (config->jobs[i].id == id)
            return (int)i;
    }

    return -1;
}

static int find_barrier(const Config *config, const char *name) {
    for (size_t i = 0; i < config->barrier_count; i++) {
        if (strcmp(config->barriers[i].name, name) == 0) {
            return (int)i;
        }
    }

    return -1;
}

static bool positive_integer(const cJSON *item) {
    return cJSON_IsNumber(item) &&
        item->valueint > 0 &&
        item->valuedouble == item->valueint;
}

static bool valid_string(const cJSON *item, size_t capacity) {
    return cJSON_IsString(item) &&
        item->valuestring != NULL
        && item->valuestring[0] != '\0'
        && strlen(item->valuestring) < capacity;
}

static bool config_error(const char *message) {
    fprintf(stderr, "Configuration error: %s\n", message);
    return false;
}

static bool parse_config(cJSON *root, Config *config) {
    if (!cJSON_IsObject(root)) {
        return config_error("Expected JSON object");
    }

    cJSON *limit = cJSON_GetObjectItemCaseSensitive(root, "max_parallel");

    if (!positive_integer(limit)) {
        return config_error("Invalid max_parallel");
    }

    config->max_parallel = (size_t)limit->valueint;

    cJSON *barriers = cJSON_GetObjectItemCaseSensitive(root, "barriers");

    if (!cJSON_IsArray(barriers) || cJSON_GetArraySize(barriers) > MAX_BARRIERS)
        return config_error("Invalid barriers array");

    cJSON *item;

    cJSON_ArrayForEach(item, barriers) {
        if (!valid_string(item, MAX_NAME))
            return config_error("Invalid barrier name");

        if (find_barrier(config, item->valuestring) != -1)
            return config_error("Duplicate barrier");

        Barrier *barrier = &config->barriers[config->barrier_count++];

        strcpy(barrier->name, item->valuestring);
    }

    cJSON *jobs = cJSON_GetObjectItemCaseSensitive(root, "jobs");

    if (!cJSON_IsArray(jobs) || cJSON_GetArraySize(jobs) == 0 || cJSON_GetArraySize(jobs) > MAX_JOBS)
        return config_error("Invalid job array");

    cJSON_ArrayForEach(item, jobs) {
        cJSON *id = cJSON_GetObjectItemCaseSensitive(item, "id");
        cJSON *command = cJSON_GetObjectItemCaseSensitive(item, "command");

        if (!positive_integer(id))
            return config_error("Invalid job ID");

        if (find_job(config, id->valueint) != -1)
            return config_error("Duplicate job ID");

        if (!valid_string(command, MAX_COMMAND))
            return config_error("Invalid command");

        Job *job = &config->jobs[config->job_count++];

        job->id = id->valueint;
        strcpy(job->command, command->valuestring);

        job->state = PENDING;
        job->barrier_index = -1;

        cJSON *barrier = cJSON_GetObjectItemCaseSensitive(item, "barrier");

        if (barrier) {
            if (!valid_string(barrier, MAX_NAME))
                return config_error("Invalid barrier");

            int index = find_barrier(config, barrier->valuestring);

            if (index == -1)
                return config_error("Unknown barrier");

            job->barrier_index = index;
            config->barriers[index].total++;
        }
    }

    size_t i = 0;

    cJSON_ArrayForEach(item, jobs) {
        Job *job = &config->jobs[i++];

        cJSON *dependencies = cJSON_GetObjectItemCaseSensitive(item, "dependencies");

        if (!cJSON_IsArray(dependencies) ||
            cJSON_GetArraySize(dependencies) > MAX_JOBS)
            return config_error("Invalid dependencies");

        cJSON *dependency;

        cJSON_ArrayForEach(dependency, dependencies) {
            if (!positive_integer(dependency))
                return config_error("Invalid dependency ID");

            int index = find_job(config, dependency->valueint);

            if (index == -1)
                return config_error("Unknown dependency");

            for (size_t j = 0; j < job->dependency_count; j++) {
                if (job->dependencies[j] == index)
                    return config_error("Duplicate dependency");
            }

            job->dependencies[job->dependency_count++] = index;
        }
    }

    return true;
}

bool load_config(const char *filename, Config *config) {
    memset(config, 0, sizeof(*config));

    char *buffer = read_file(filename);

    if (!buffer)
        return config_error("Cannot read file");

    cJSON *root = cJSON_ParseWithOpts(buffer, NULL, 1);
    free(buffer);

    if (!root)
        return config_error("Invalid JSON syntax");

    bool result = parse_config(root, config);

    cJSON_Delete(root);

    return result;
}