#ifndef GRAPH_H
#define GRAPH_H

#include "config.h"

bool validate_graph(const Config *config);
bool job_is_ready(const Config *config, size_t index);

#endif
