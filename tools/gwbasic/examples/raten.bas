10 REM Guess the number
20 RANDOMIZE TIMER
30 Z = INT(RND * 100) + 1: N = 0
40 PRINT "Ich denke mir eine Zahl von 1 bis 100."
50 INPUT "Dein Tipp"; T
60 N = N + 1
70 IF T < Z THEN PRINT "Zu klein": GOTO 50
80 IF T > Z THEN PRINT "Zu groá": GOTO 50
90 PRINT "Richtig nach"; N; "Versuchen."
100 INPUT "Noch einmal (J/N)"; A$
110 IF A$ = "J" OR A$ = "j" THEN 30
