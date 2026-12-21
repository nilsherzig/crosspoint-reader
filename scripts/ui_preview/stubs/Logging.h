#pragma once
#include <cstdio>
#define LOG_ERR(t, f, ...) fprintf(stderr, "[%s] " f "\n", t, ##__VA_ARGS__)
#define LOG_INF(...) ((void)0)
#define LOG_DBG(...) ((void)0)
