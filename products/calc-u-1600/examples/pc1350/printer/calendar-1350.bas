100 REM *** Year calendar ***
110 REM Any year from 1752 on, printed on the CE-126P
120 CLEAR :CLS :WAIT 0:PRINT "*** Year calendar ***"
130 INPUT "Year=? ";Y:IF Y<1752 THEN 120
200 REM F$: blanks, days 1-20   L$: days 15-31
210 DIM F$(0)*78,L$(0)*51,M$(0)*51,N$(0)*14
220 F$(0)="                  "
230 FOR T=1 TO 20:F$(0)=F$(0)+RIGHT$ ("  "+STR$ T,3):NEXT T
240 FOR T=15 TO 31:L$(0)=L$(0)+" "+STR$ T:NEXT T
300 REM S: weekday of January 1, Monday is 0
310 P=Y-1:S=P+INT (P/4)-INT (P/100)+INT (P/400)
320 S=S-7*INT (S/7)
400 REM E: 1 in a leap year, else 0
410 E=(Y=4*INT (Y/4))-(Y=100*INT (Y/100))+(Y=400*INT (Y/400))
500 REM Print the months: name N$, D days
510 LPRINT "    Calendar "+STR$ Y
520 FOR M=1 TO 12
530 READ N$(0),D:IF M=2 THEN LET D=D+E
540 N$(0)=N$(0)+" "+STR$ Y
550 LPRINT " "
560 LPRINT LEFT$ ("         ",(22-LEN N$(0))/2)+N$(0)
570 LPRINT " Mo Tu We Th Fr Sa Su"
580 GOSUB 700
590 S=S+D-28:IF S>6 THEN LET S=S-7
600 NEXT M
610 LPRINT " ":CLS :END
700 REM Weeks of a month: T is the day under Mo
710 M$(0)=LEFT$ (L$(0),3*(D-14))
720 FOR T=1-S TO 14 STEP 7:LPRINT MID$ (F$(0),3*T+16,21):NEXT T
730 FOR T=T TO D STEP 7:LPRINT MID$ (M$(0),3*T-44,21):NEXT T
740 RETURN
800 REM Name and days of each month
810 DATA "January",31,"February",28,"March",31
820 DATA "April",30,"May",31,"June",30
830 DATA "July",31,"August",31,"September",30
840 DATA "October",31,"November",30,"December",31
