// parser.h: what parser.c offers to calc.c
#pragma once

// Calculates text such as "2 * (3 + 4)". Returns 0 if it worked, otherwise the position
// of the error, counted from 1
int calculate(const char *text, double *result);
