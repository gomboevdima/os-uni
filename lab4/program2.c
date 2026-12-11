#include <dlfcn.h>
#include <stdio.h>
#include <math.h>

int main(void) {
    void *handle = dlopen("./libimpl1.dylib", RTLD_NOW);
    if (handle == NULL) {
        printf("Не удалось загрузить библиотеку impl1\n");
        return 1;
    }

    float (*integral_fn)(float, float, float);
    float (*area_fn)(float, float);

    integral_fn = (float (*)(float, float, float))
        dlsym(handle, "sin_integral");

    area_fn = (float (*)(float, float))
        dlsym(handle, "area");

    if (integral_fn == NULL || area_fn == NULL) {
        printf("Одна из или обе функции не найдены\n");
        dlclose(handle);
        return 1;
    }

    int command;
    int count;
    int current_impl = 1;

    while ((count = scanf("%d", &command)) == 1) {
        if (command == 0) {
            dlclose(handle);

            if (current_impl == 1) {
                current_impl = 2;
                handle = dlopen("./libimpl2.dylib", RTLD_NOW);
                if (handle == NULL) {
                    printf("Не удалось загрузить библиотеку impl2\n");
                    return 1;
                }
                integral_fn = (float (*)(float, float, float))
                    dlsym(handle, "sin_integral");

                area_fn = (float (*)(float, float))
                    dlsym(handle, "area");

                if (integral_fn == NULL || area_fn == NULL) {
                    printf("Одна из или обе функции не найдены\n");
                    dlclose(handle);
                    return 1;
                }

            } else {
                current_impl = 1;
                handle = dlopen("./libimpl1.dylib", RTLD_NOW);
                if (handle == NULL) {
                    printf("Не удалось загрузить библиотеку impl1\n");
                    return 1;
                }

                integral_fn = (float (*)(float, float, float))
                    dlsym(handle, "sin_integral");

                area_fn = (float (*)(float, float))
                    dlsym(handle, "area");

                if (integral_fn == NULL || area_fn == NULL) {
                    printf("Одна из или обе функции не найдены\n");
                    dlclose(handle);
                    return 1;
                }
            }
            printf("Выбрана реализация №%d\n", current_impl);
            continue;
        }


        float a, b, e;
        if (command == 1) {
            if (scanf("%f %f %f", &a, &b, &e) != 3) {
                printf("Ошибка ввода параметров\n");
                dlclose(handle);
                return 1;
            }
            if (!isfinite(a) || !isfinite(b) || !isfinite(e) || e <= 0 || a > b) {
                printf("Требуются конечные числа, положительный шаг и a <= b\n");
                dlclose(handle);
                return 1;
            }
            float integral = integral_fn(a, b, e);
            if (!isfinite(integral)) {
                printf("Не удалось вычислить интеграл: слишком маленький шаг или результат вне диапазона\n");
                dlclose(handle);
                return 1;
            }
            printf("Интеграл sin(x) на [%g, %g], шаг %g: %.6f\n", a, b, e, integral);
        } else if (command == 2) {
            if (scanf("%f %f", &a, &b) != 2) {
                printf("Ошибка ввода параметров\n");
                dlclose(handle);
                return 1;
            }
            if (!isfinite(a) || !isfinite(b) || a <= 0 || b <= 0) {
                printf("Стороны должны быть конечными положительными числами\n");
                dlclose(handle);
                return 1;
            }
            printf("Площадь фигуры со сторонами %g и %g: %.6f\n", a, b, area_fn(a, b));
        } else {
            printf("Данная команда не поддерживается\n");
            dlclose(handle);
            return 1;
        }
    }

    if (count != EOF) {
        printf("Ошибка ввода команды\n");
        dlclose(handle);
        return 1;
    }

    dlclose(handle);
    return 0;
}