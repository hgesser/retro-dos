10 REM Sinuskurve als Textgrafik, zum Ausprobieren der Gleitkommazahlen
20 CLS
30 PI = 4 * ATN(1)
40 FOR I = 0 TO 23
50   Y = SIN(I * PI / 12)
60   COLOR 7: PRINT USING "##.#### "; Y;
70   COLOR 9 + I MOD 6
80   PRINT TAB(40 + INT(Y * 28 + .5)); CHR$(219)
90 NEXT I
100 COLOR 7
