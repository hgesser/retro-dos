10 REM Graphics with SCREEN 2: 640 x 200 pixels, 2 colors
20 SCREEN 2: KEY OFF: CLS
30 WINDOW (-10, -1.2) - (10, 1.2)
40 LINE (-10, 0) - (10, 0), , , &HCCCC
50 LINE (0, -1.2) - (0, 1.2), , , &HCCCC
60 PSET (-10, SIN(-10))
70 FOR X = -10 TO 10 STEP .05: LINE - (X, SIN(X)): NEXT
80 FOR X = -10 TO 10 STEP .02
90 IF X = 0 THEN Y = 1 ELSE Y = SIN(3 * X) / (3 * X)
100 PSET (X, Y)
110 NEXT
120 LOCATE 1, 1: PRINT "SIN(X) und SIN(3X)/3X"
130 LOCATE 24, 1: PRINT "Taste druecken";
140 A$ = INPUT$(1)
150 SCREEN 0
