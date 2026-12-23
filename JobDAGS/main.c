// my var is 36 = JSON + BARRIER

#include "config.h"
#include "graph.h"
#include "scheduler.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <config.json>\n", argv[0]);
        return EXIT_FAILURE;
    }

    Config config;

    if (!load_config(argv[1], &config))
        return EXIT_FAILURE;

    printf("[OK] Configuration loaded\n");

    if (!validate_graph(&config))
        return EXIT_FAILURE;

    printf("[OK] Graph validated\n");

    if (!run_scheduler(&config)) {
        fprintf(stderr, "[ERROR] DAG execution failed\n");
        return EXIT_FAILURE;
    }

    printf("[OK] All jobs completed successfully\n");

    return EXIT_SUCCESS;
}