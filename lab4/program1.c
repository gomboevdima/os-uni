#include "contract.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    int command;
    int count;
    while ((count = scanf("%d", &command)) == 1) {
        float a, b, e;
        if (command == 1) {
            if (scanf("%f %f %f", &a, &b, &e) != 3) {
                printf("Ошибка ввода параметров\n");
                return 1;
            }
            if (!isfinite(a) || !isfinite(b) || !isfinite(e) || e <= 0 || a > b) {
                printf("Требуются конечные числа, положительный шаг и a <= b\n");
                return 1;
            }
            float integral = sin_integral(a, b, e);
            if (!isfinite(integral)) {
                printf("Не удалось вычислить интеграл: слишком маленький шаг или результат вне диапазона\n");
                return 1;
            }
            printf("Интеграл sin(x) на [%g, %g], шаг %g: %.6f\n", a, b, e, integral);
        } else if (command == 2) {
            if (scanf("%f %f", &a, &b) != 2) {
                printf("Ошибка ввода параметров\n");
                return 1;
            }
            if (!isfinite(a) || !isfinite(b) || a <= 0 || b <= 0) {
                printf("Стороны должны быть конечными положительными числами\n");
                return 1;
            }
            printf("Площадь фигуры со сторонами %g и %g: %.6f\n", a, b, area(a, b));
        } else {
            printf("Данная команда не поддерживается\n");
            return 1;
        }
    }

    if (count != EOF) {
        printf("Ошибка ввода команды\n");
        return 1;
    }

    return 0;
}