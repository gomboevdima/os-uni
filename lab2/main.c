#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <limits.h>

typedef struct {
    int main_part;
    int imaginary_part;
} COMPLEX_NUM;

typedef struct {
    unsigned int m;
    unsigned int n;
    COMPLEX_NUM **data;
} MATRIX;

typedef struct {
    const MATRIX *A;
    const MATRIX *B;
    MATRIX *C;
    unsigned int from;
    unsigned int end;
} ThreadData;

void fatal_error(const char *message) {
    fprintf(stderr, "%s\n", message);
    _exit(1);
}

MATRIX create_matrix(unsigned int m, unsigned int n) {
    MATRIX mat;

    mat.m = m;
    mat.n = n;
    mat.data = malloc(m * sizeof(COMPLEX_NUM *));

    if (mat.data == NULL) {
        fatal_error("Ошибка: не удалось выделить память для матрицы.");
    }

    for (unsigned int i = 0; i < m; i++) {
        mat.data[i] = malloc(n * sizeof(COMPLEX_NUM));

        if (mat.data[i] == NULL) {
            for (unsigned int j = 0; j < i; j++) {
                free(mat.data[j]);
            }

            free(mat.data);
            fatal_error("Ошибка: не удалось выделить память для строки матрицы.");
        }
    }

    return mat;
}

void free_matrix(MATRIX mat) {
    for (unsigned int i = 0; i < mat.m; i++) {
        free(mat.data[i]);
    }

    free(mat.data);
}

void fill_matrix(MATRIX *mat) {
    for (unsigned int i = 0; i < mat->m; i++) {
        for (unsigned int j = 0; j < mat->n; j++) {
            mat->data[i][j].main_part =
                (int)((i * 17 + j * 13) % 11) - 5;

            mat->data[i][j].imaginary_part =
                (int)((i * 7 + j * 19) % 11) - 5;
        }
    }
}

COMPLEX_NUM multiply_complex(COMPLEX_NUM num1, COMPLEX_NUM num2) {
    COMPLEX_NUM result;

    result.main_part =
        num1.main_part * num2.main_part -
        num1.imaginary_part * num2.imaginary_part;

    result.imaginary_part =
        num1.main_part * num2.imaginary_part +
        num1.imaginary_part * num2.main_part;

    return result;
}

void calculate_rows(const MATRIX *A, const MATRIX *B, MATRIX *C,
                    unsigned int from, unsigned int end) {
    for (unsigned int i = from; i < end; i++) {
        for (unsigned int j = 0; j < C->n; j++) {
            COMPLEX_NUM sum = {0, 0};

            for (unsigned int k = 0; k < A->n; k++) {
                COMPLEX_NUM product =
                    multiply_complex(A->data[i][k], B->data[k][j]);

                sum.main_part += product.main_part;
                sum.imaginary_part += product.imaginary_part;
            }

            C->data[i][j] = sum;
        }
    }
}

MATRIX multiply_matrices_serial(const MATRIX *A, const MATRIX *B) {
    if (A->n != B->m) {
        fatal_error("Ошибка: матрицы нельзя перемножить.");
    }

    MATRIX C = create_matrix(A->m, B->n);

    calculate_rows(A, B, &C, 0, C.m);

    return C;
}

void *worker(void *arg) {
    ThreadData *data = (ThreadData *)arg;

    calculate_rows(data->A, data->B, data->C,
                   data->from, data->end);

    return NULL;
}

MATRIX multiply_matrices_parallel(const MATRIX *A, const MATRIX *B,
                                  unsigned int thread_count) {
    if (A->n != B->m) {
        fatal_error("Ошибка: матрицы нельзя перемножить.");
    }

    if (thread_count == 0) {
        fatal_error("Ошибка: количество потоков равно нулю.");
    }

    MATRIX C = create_matrix(A->m, B->n);

    pthread_t *threads = malloc(thread_count * sizeof(pthread_t));
    ThreadData *thread_data = malloc(thread_count * sizeof(ThreadData));

    if (threads == NULL || thread_data == NULL) {
        free(threads);
        free(thread_data);
        free_matrix(C);
        fatal_error("Ошибка: не удалось выделить память для потоков.");
    }

    for (unsigned int t = 0; t < thread_count; t++) {
        thread_data[t].A = A;
        thread_data[t].B = B;
        thread_data[t].C = &C;

        thread_data[t].from = C.m * t / thread_count;
        thread_data[t].end = C.m * (t + 1) / thread_count;

        int error = pthread_create(&threads[t], NULL,
                                   worker, &thread_data[t]);

        if (error != 0) {
            fatal_error("Ошибка: не удалось создать поток.");
        }
    }

    for (unsigned int t = 0; t < thread_count; t++) {
        int error = pthread_join(threads[t], NULL);

        if (error != 0) {
            fatal_error("Ошибка: не удалось дождаться потока.");
        }
    }

    free(threads);
    free(thread_data);

    return C;
}

int matrices_equal(const MATRIX *A, const MATRIX *B) {
    if (A->m != B->m || A->n != B->n) {
        return 0;
    }

    for (unsigned int i = 0; i < A->m; i++) {
        for (unsigned int j = 0; j < A->n; j++) {
            if (A->data[i][j].main_part != B->data[i][j].main_part ||
                A->data[i][j].imaginary_part != B->data[i][j].imaginary_part) {
                return 0;
            }
        }
    }

    return 1;
}

double elapsed_ms(struct timespec start, struct timespec end) {
    return (double)(end.tv_sec - start.tv_sec) * 1000.0 +
           (double)(end.tv_nsec - start.tv_nsec) / 1000000.0;
}

int parse_positive_uint(const char *text, unsigned int *result) {
    unsigned int value = 0;

    if (text[0] == '\0') {
        return 0;
    }

    for (unsigned int i = 0; text[i] != '\0'; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return 0;
        }

        unsigned int digit = (unsigned int)(text[i] - '0');

        if (value > (UINT_MAX - digit) / 10) {
            return 0;
        }

        value = value * 10 + digit;
    }

    if (value == 0) {
        return 0;
    }

    *result = value;
    return 1;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Ошибка: должен быть передан один аргумент.\n");
        printf("Использование: ./OC <количество_потоков>\n");
        return 1;
    }

    unsigned int thread_count;

    if (!parse_positive_uint(argv[1], &thread_count)) {
        printf("Ошибка: количество потоков — положительное целое число.\n");
        return 1;
    }

    const unsigned int size = 500;

    MATRIX A = create_matrix(size, size);
    MATRIX B = create_matrix(size, size);

    fill_matrix(&A);
    fill_matrix(&B);

    struct timespec start;
    struct timespec end;

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        fatal_error("Ошибка: не удалось получить время.");
    }

    MATRIX serial_result = multiply_matrices_serial(&A, &B);

    if (clock_gettime(CLOCK_MONOTONIC, &end) != 0) {
        fatal_error("Ошибка: не удалось получить время.");
    }

    double serial_time = elapsed_ms(start, end);

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        fatal_error("Ошибка: не удалось получить время.");
    }

    MATRIX parallel_result =
        multiply_matrices_parallel(&A, &B, thread_count);

    if (clock_gettime(CLOCK_MONOTONIC, &end) != 0) {
        fatal_error("Ошибка: не удалось получить время.");
    }

    double parallel_time = elapsed_ms(start, end);
    int results_are_equal = matrices_equal(&serial_result, &parallel_result);

    printf("Размер матриц: %u x %u\n", size, size);
    printf("Количество потоков: %u\n", thread_count);
    printf("Последовательная версия: %.3f мс\n", serial_time);
    printf("Параллельная версия: %.3f мс\n", parallel_time);

    if (parallel_time > 0.0) {
        double speedup = serial_time / parallel_time;
        double efficiency = speedup / thread_count;

        printf("Ускорение: %.3f\n", speedup);
        printf("Эффективность: %.3f\n", efficiency);
    }

    if (results_are_equal) {
        printf("Проверка: результаты совпадают.\n");
    } else {
        printf("Проверка: ОШИБКА, результаты различаются.\n");
    }

    free_matrix(serial_result);
    free_matrix(parallel_result);
    free_matrix(A);
    free_matrix(B);

    return results_are_equal ? 0 : 1;
}