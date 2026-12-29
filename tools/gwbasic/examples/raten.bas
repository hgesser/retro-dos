10 REM Guess the number
20 RANDOMIZE TIMER
30 Z = INT(RND * 100) + 1: N = 0
40 PRINT "I am thinking of a number from 1 to 100."
50 INPUT "Your guess"; T
60 N = N + 1
70 IF T < Z THEN PRINT "Too small": GOTO 50
80 IF T > Z THEN PRINT "Too large": GOTO 50
90 PRINT "Correct after"; N; "attempts."
100 INPUT "Again (Y/N)"; A$
110 IF A$ = "Y" OR A$ = "y" THEN 30
