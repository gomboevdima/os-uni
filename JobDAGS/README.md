# JobDAGS — курсовой проект по операционным системам

Вариант 36: JSON + Barrier. Язык C17, POSIX.

Планировщик читает граф задач из JSON, проверяет его корректность, запускает независимые задачи параллельно с заданным ограничением и учитывает именованные барьеры. При ошибке задачи останавливает выполнение графа и запущенные задачи.

## Сборка и запуск (macOS, Homebrew)

Из корневой директории проекта:

```bash
brew install cjson
gcc -std=c17 -Wall -Wextra -Wpedantic -Werror \
    -I"$(brew --prefix cjson)/include" \
    -L"$(brew --prefix cjson)/lib" \
    main.c config.c graph.c scheduler.c \
    -lcjson -o scheduler
./scheduler config.json
```

Если cJSON уже установлена, первую команду можно пропустить. На Linux с установленным пакетом разработки cJSON (например, libcjson-dev для Debian/Ubuntu) можно собрать командой `gcc -std=c17 -Wall -Wextra -Wpedantic -Werror main.c config.c graph.c scheduler.c -lcjson -o scheduler` при стандартных путях установки.

## Структура конфигурации

```json
{
  "max_parallel": 2,
  "barriers": ["b1"],
  "jobs": [
    {"id": 1, "command": "sleep 1", "dependencies": [], "barrier": "b1"},
    {"id": 2, "command": "sleep 3", "dependencies": [], "barrier": "b1"},
    {"id": 3, "command": "echo Finished", "dependencies": [1, 2]}
  ]
}
```

- `max_parallel` — положительное целое, предел одновременно выполняемых задач.
- `barriers` — массив уникальных имён барьеров (пустой массив, если барьеров нет).
- `jobs` — непустой массив задач; `id` — уникальное положительное целое число, `command` — команда, `dependencies` — массив ID предшественников, `barrier` — необязательное имя объявленного барьера.
- Зависимые от участника барьера задачи запускаются только после успешного завершения всех участников этого барьера.
- Ограничения реализации: 64 задачи, 32 барьера, до 511 байт в команде, до 63 байт в имени барьера, размер конфигурации до 1 МиБ.

## Модули

| Файл | Назначение |
|---|---|
| `main.c` | Чтение конфигурации, проверка и запуск |
| `config.c`, `config.h` | Чтение файла через POSIX, разбор cJSON, структуры данных |
| `graph.c`, `graph.h` | Проверка связности (DFS), циклов (алгоритм Кана), готовности задач и барьеров |
| `scheduler.c`, `scheduler.h` | Запуск процессов, ожидание завершения, отмена при ошибке |

Команды запускаются через `/bin/sh -c`; используйте только доверенные конфигурации. Предполагается, что команды не создают отделённые фоновые процессы, самостоятельно покидающие группу процессов. Барьеры реализованы на уровне планировщика, без pthread_barrier_t.

## Тестирование

Запуск отдельного теста: `./scheduler tests/barrier.json`.

| Тест | Ожидаемый результат | Код выхода |
|---|---|---:|
| valid.json | Все задачи выполнены | 0 |
| cycle.json | Graph contains a cycle | 1 |
| disconnected.json | Graph is disconnected | 1 |
| no_start.json | Graph has no start or end jobs | 1 |
| no_end.json | Graph has no start or end jobs | 1 |
| failure.json | Ошибка Job 1, отмена Job 2; Job 3 не запускается | 1 |
| parallel.json | Две задачи по 2 с выполняются примерно за 2 с | 0 |
| sequential.json | Те же задачи выполняются примерно за 4 с | 0 |
| barrier.json | Job 3 и 4 запускаются только после завершения b1 (около 3 с) | 0 |
| barrier_deadlock.json | Barrier deadlock detected | 1 |
| invalid.json | Invalid JSON syntax | 1 |

Сравнение времени:

```bash
time ./scheduler tests/parallel.json
time ./scheduler tests/sequential.json
```

Запуск всех тестовых конфигураций (часть из них должна завершиться ошибкой):

```bash
for f in tests/*.json; do
    echo "=== $f ==="
    ./scheduler "$f"
    echo "Exit code: $?"
done
```

Время выполнения и PID могут отличаться в зависимости от системы.
