#include <unistd.h>
#include <sys/types.h>
#include <fcntl.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include "shared.h"
#include <semaphore.h>
#include <signal.h>
#include <time.h>

int write_all(int fd, const char *text, size_t length) {
    while (length > 0) {
        ssize_t count = write(fd, text, length);
        if (count <= 0) return -1;
        text += count;
        length -= (size_t)count;
    }
    return 0;
}

void int_to_str(int num, char *result) {
    long long value = num;
    int curr = 0;
    long long d = 1;

    if (value < 0) {
        result[curr] = '-';
        curr++;
        value = -value;
    }
    long long copy = value;

    while (copy >= 10) {
        copy /= 10;
        d *= 10;
    }

    while (d >= 1) {
        result[curr] = (char)((value / d) + '0');
        value %= d;
        ++curr;
        d /= 10;
    }

    result[curr] = '\0';
}

int main(int argc, char *argv[]) {
    char filename[100];

    if (argc == 2) {
        if (strlen(argv[1]) >= sizeof(filename)) {
            const char message[] = "Слишком длинное имя файла\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            return 1;
        }
        strcpy(filename, argv[1]);
    } else if (argc == 1) {
        size_t length = 0;
        ssize_t res;
        char ch;
        while ((res = read(STDIN_FILENO, &ch, 1)) > 0 && ch != '\n') {
            if (length == sizeof(filename) - 1) {
                const char message[] = "Слишком длинное имя файла\n";
                write(STDERR_FILENO, message, sizeof(message) - 1);
                return 1;
            }
            filename[length++] = ch;
        }

        if (res == -1) {
            const char message[] = "Ошибка чтения имени файла\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            return 1;
        } else if (res == 0 && length == 0) {
            return 0;
        }
        filename[length] = '\0';
    } else {
        const char message[] = "Использование: ./parent [имя файла]\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        return 1;
    }

    int fd = open(filename, O_RDONLY);

    if (fd == -1) {
        const char message[] = "Не удалось открыть файл\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        return 1;
    }

    int curr_pid = getpid();
    char curr[100];
    int_to_str(curr_pid, curr);

    char shm_name[100] = "/lab3_shm_";
    strcat(shm_name, curr);

    int shm_fd = shm_open(shm_name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (shm_fd == -1) {
        const char message[] = "Не удалось создать объект общей памяти\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        close(fd);
        return 1;
    }

    if (ftruncate(shm_fd, (off_t) sizeof(SharedData)) == -1) {
        const char message[] = "Не удалось задать размер общей памяти\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);

        close(shm_fd);
        shm_unlink(shm_name);
        close(fd);
        return 1;
    }

    SharedData *shared = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);

    if (shared == MAP_FAILED) {
        const char message[] = "Не удалось отобразить общую память\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        close(shm_fd);
        close(fd);
        shm_unlink(shm_name);
        return 1;
    }

    char empty_name[100] = "/lab3_empty_";
    strcat(empty_name, curr);
    char ready_name[100] = "/lab3_ready_";
    strcat(ready_name, curr);

    sem_t *empty = sem_open(empty_name, O_CREAT | O_EXCL, 0600, 1);
    if (empty == SEM_FAILED) {
        const char message[] = "Не удалось создать семафор empty\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        munmap(shared, sizeof(SharedData));
        close(shm_fd);
        close(fd);
        shm_unlink(shm_name);
        return 1;
    }

    sem_t *ready = sem_open(ready_name, O_CREAT | O_EXCL, 0600, 0);
    if (ready == SEM_FAILED) {
        const char message[] = "Не удалось создать семафор ready\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        munmap(shared, sizeof(SharedData));
        close(shm_fd);
        close(fd);
        shm_unlink(shm_name);
        sem_close(empty);
        sem_unlink(empty_name);
        return 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        const char message[] = "Не удалось создать дочерний процесс\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        close(shm_fd);
        shm_unlink(shm_name);
        close(fd);
        munmap(shared, sizeof(SharedData));
        sem_close(empty);
        sem_close(ready);
        sem_unlink(empty_name);
        sem_unlink(ready_name);
        return 1;
    }

    if (pid == 0) {
        if (dup2(fd, STDIN_FILENO) == -1) {
            const char message[] = "Ошибка перенаправления стандартного ввода дочернего процесса\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            close(fd);
            return 1;
        }

        if (fd != STDIN_FILENO) {
            close(fd);
        }

        execl("./child", "child", shm_name, empty_name, ready_name, (char *)NULL);

        const char message[] = "Не удалось запустить child\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        return 1;
    }

    close(fd);

    int result = 0;
    int child_reaped = 0;
    int status = 0;
    signal(SIGPIPE, SIG_IGN);
    while (1) {
        if (sem_trywait(ready) == -1) {
            if (child_reaped) {
                const char message[] = "Дочерний процесс завершился без сообщения о конце обработки\n";
                write(STDERR_FILENO, message, sizeof(message) - 1);
                result = 1;
                break;
            }
            pid_t ended = waitpid(pid, &status, WNOHANG);
            if (ended == -1) {
                const char message[] = "Ошибка проверки дочернего процесса\n";
                write(STDERR_FILENO, message, sizeof(message) - 1);
                result = 1;
                break;
            }
            if (ended == pid) {
                child_reaped = 1;
                continue;
            }
            const struct timespec pause = {0, 10000000};
            nanosleep(&pause, NULL);
            continue;
        }

        if (shared->finished == 1) {
            break;
        }

        int sum = shared->sum;
        char text[32];
        int_to_str(sum, text);
        if (write_all(STDOUT_FILENO, text, strlen(text)) == -1 ||
            write_all(STDOUT_FILENO, "\n", 1) == -1) {
            const char message[] = "Ошибка вывода суммы\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            result = 1;
            break;
        }

        if (sem_post(empty) == -1) {
            const char message[] = "Не удалось сообщить об освобождении места\n";
            write(STDERR_FILENO, message, sizeof(message) - 1);
            result = 1;
            break;
        }
    }

    if (result != 0 && !child_reaped) kill(pid, SIGKILL);
    if (!child_reaped && waitpid(pid, &status, 0) == -1) {
        char const message[] = "Ошибка ожидания дочернего процесса\n";
        write(STDERR_FILENO, message, sizeof(message) - 1);
        munmap(shared, sizeof(SharedData));
        close(shm_fd);
        shm_unlink(shm_name);
        sem_close(empty);
        sem_close(ready);
        sem_unlink(empty_name);
        sem_unlink(ready_name);
        return 1;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) result = 1;

    munmap(shared, sizeof(SharedData));
    close(shm_fd);
    shm_unlink(shm_name);
    sem_close(empty);
    sem_close(ready);
    sem_unlink(empty_name);
    sem_unlink(ready_name);
    return result;
}
