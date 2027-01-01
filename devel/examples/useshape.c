// useshape.c: a program that uses the library
// tcc useshape.c -lshapes

#include <stdio.h>
#include <shapes.h>

int main(void)
{
    printf("Circle with radius 2: %.3f\n", circle_area(2));
    printf("Square with side 2:   %.3f\n", square_area(2));
    return 0;
}
