#include "shared.h"
#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <limits.h>
#include <semaphore.h>

int send_result(SharedData *shared, sem_t *empty, sem_t *ready,
                int sum, int finished) {
    if (sem_wait(empty) == -1) return -1;
    shared->sum = sum;
    shared->finished = finished;
    return sem_post(ready);
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        const char message[] = "Ожидались имена общей памяти и двух семафоров\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        return 1;
    }

    sem_t *ready = sem_open(argv[3], 0);
    if (ready == SEM_FAILED) {
        const char message[] = "Не удалось открыть семафор ready\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        return 1;
    }

    int shm_fd = shm_open(argv[1], O_RDWR, 0);

    if (shm_fd == -1) {
        const char message[] = "Не удалось открыть общую память\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        sem_post(ready);
        sem_close(ready);
        return 1;
    }

    SharedData *shared = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);

    if (shared == MAP_FAILED) {
        const char message[] = "Не удалось отобразить общую память\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        close(shm_fd);
        sem_post(ready);
        sem_close(ready);
        return 1;
    }

    sem_t *empty = sem_open(argv[2], 0);

    if (empty == SEM_FAILED) {
        const char message[] = "Не удалось открыть семафор empty\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        munmap(shared, sizeof(SharedData));
        close(shm_fd);
        sem_post(ready);
        sem_close(ready);
        return 1;
    }

    int sum = 0;
    long long number = 0;
    char ch;
    int has_data = 0;
    ssize_t count;
    int sign = 1;
    int token_started = 0;
    int has_digit = 0;

    while ((count = read(STDIN_FILENO, &ch, 1)) > 0) {
        if (ch >= '0' && ch <= '9') {
            has_data = 1;
            has_digit = 1;
            token_started = 1;
            long long limit = INT_MAX;
            if (sign == -1) limit = -(long long)INT_MIN;
            int digit = ch - '0';
            if (number > (limit - digit) / 10) {
                const char message[] = "Число выходит за диапазон int\n";
                write(STDERR_FILENO, message, sizeof(message) - 1);
                if (send_result(shared, empty, ready, 0, -1) == -1) {
                    const char notification[] = "Не удалось сообщить родителю об ошибке\n";
                    write(STDERR_FILENO, notification, sizeof(notification) - 1);
                }
                sem_close(empty);
                sem_close(ready);
                munmap(shared, sizeof(SharedData));
                close(shm_fd);
                return 1;
            }
            number = number * 10 + digit;
        } else if ((ch == '-' || ch == '+') && !token_started) {
            sign = ch == '-' ? -1 : 1;
            token_started = 1;
        } else if (ch == ' ' || ch == '\n' || ch == '\t' ||
                   ch == '\r' || ch == '\v' || ch == '\f') {
            if (token_started && !has_digit) {
                const char message[] = "После знака ожидались цифры\n";
                write(STDERR_FILENO, message, sizeof(message) - 1);
                if (send_result(shared, empty, ready, 0, -1) == -1) {
                    const char notification[] = "Не удалось сообщить родителю об ошибке\n";
                    write(STDERR_FILENO, notification, sizeof(notification) - 1);
                }
                sem_close(empty);
                sem_close(ready);
                munmap(shared, sizeof(SharedData));
                close(shm_fd);
                return 1;
            }
            long long next_sum = (long long)sum + number * sign;
            if (next_sum < INT_MIN || next_sum > INT_MAX) {
                const char message[] = "Сумма выходит за диапазон int\n";
                write(STDERR_FILENO, message, sizeof(message) - 1);
                if (send_result(shared, empty, ready, 0, -1) == -1) {
                    const char notification[] = "Не удалось сообщить родителю об ошибке\n";
                    write(STDERR_FILENO, notification, sizeof(notification) - 1);
                }
                sem_close(empty);
                sem_close(ready);
                munmap(shared, sizeof(SharedData));
                close(shm_fd);
                return 1;
            }
            sum = (int)next_sum;
            number = 0;
            sign = 1;
            token_started = 0;
            has_digit = 0;
        } else {
            const char message[] = "Недопустимый символ во входном файле\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            if (send_result(shared, empty, ready, 0, -1) == -1) {
                const char notification[] = "Не удалось сообщить родителю об ошибке\n";
                write(STDERR_FILENO, notification, sizeof(notification) - 1);
            }
            sem_close(empty);
            sem_close(ready);
            munmap(shared, sizeof(SharedData));
            close(shm_fd);
            return 1;
        }

        if (ch == '\n') {
            if (send_result(shared, empty, ready, sum, 0) == -1) {
                const char message[] = "Не удалось передать сумму родителю\n";
                write(STDERR_FILENO, message, sizeof(message) - 1);
                sem_close(empty);
                sem_close(ready);
                munmap(shared, sizeof(SharedData));
                close(shm_fd);
                return 1;
            }
            sum = 0;
            has_data = 0;
        }
    }

    if (count == -1) {
        const char message[] = "Ошибка чтения входного файла\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        if (send_result(shared, empty, ready, 0, -1) == -1) {
            const char notification[] = "Не удалось сообщить родителю об ошибке\n";
            write(STDERR_FILENO, notification, sizeof(notification) - 1);
        }
        sem_close(empty);
        sem_close(ready);
        munmap(shared, sizeof(SharedData));
        close(shm_fd);
        return 1;
    }

    if (token_started && !has_digit) {
        const char message[] = "После знака ожидались цифры\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        if (send_result(shared, empty, ready, 0, -1) == -1) {
            const char notification[] = "Не удалось сообщить родителю об ошибке\n";
            write(STDERR_FILENO, notification, sizeof(notification) - 1);
        }
        sem_close(empty);
        sem_close(ready);
        munmap(shared, sizeof(SharedData));
        close(shm_fd);
        return 1;
    }

    if (has_data) {
        long long next_sum = (long long)sum + number * sign;
        if (next_sum < INT_MIN || next_sum > INT_MAX) {
            const char message[] = "Сумма выходит за диапазон int\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            if (send_result(shared, empty, ready, 0, -1) == -1) {
                const char notification[] = "Не удалось сообщить родителю об ошибке\n";
                write(STDERR_FILENO, notification, sizeof(notification) - 1);
            }
            sem_close(empty);
            sem_close(ready);
            munmap(shared, sizeof(SharedData));
            close(shm_fd);
            return 1;
        }
        sum = (int)next_sum;
        if (send_result(shared, empty, ready, sum, 0) == -1) {
            const char message[] = "Не удалось передать сумму родителю\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            sem_close(empty);
            sem_close(ready);
            munmap(shared, sizeof(SharedData));
            close(shm_fd);
            return 1;
        }
    }

    if (send_result(shared, empty, ready, 0, 1) == -1) {
        const char message[] = "Не удалось уведомить родителя о завершении обработки\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        sem_close(empty);
        sem_close(ready);
        munmap(shared, sizeof(SharedData));
        close(shm_fd);
        return 1;
    }

    sem_close(empty);
    sem_close(ready);
    munmap(shared, sizeof(SharedData));
    close(shm_fd);
    return 0;
}
