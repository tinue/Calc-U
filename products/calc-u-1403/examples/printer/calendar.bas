100 REM ****************
101 REM * YEAR CALENDAR *
102 REM * FROM 1752 ON  *
103 REM ****************
110 CLEAR :PRINT " Year calendar":INPUT "Year=?";A
120 IF A<1752 THEN 110
130 DIM W$(6)*2,N$(0)*9,P$(0)*20
140 FOR K=0 TO 6:READ W$(K):NEXT K
150 B=A-1:Z=B+INT (B/4)-INT (B/100)+INT (B/400):Z=Z-7*INT (Z/7)
160 S=(A=4*INT (A/4))-(A=100*INT (A/100))+(A=400*INT (A/400))
170 LPRINT "Calendar "+STR$ A:LPRINT ""
180 FOR M=1 TO 12:READ N$(0),D:IF M=2 THEN LET D=D+S
190 LPRINT N$(0)+" "+STR$ A
200 FOR K=0 TO 6:P$(0)=W$(K):T=K-Z+1
210 IF T<1 THEN LET P$(0)=P$(0)+"   ":T=T+7
220 FOR T=T TO D STEP 7:P$(0)=P$(0)+RIGHT$ ("  "+STR$ T,3):NEXT T
230 LPRINT P$(0):NEXT K
240 LPRINT "":Z=Z+D-28:IF Z>6 THEN LET Z=Z-7
250 NEXT M:END
500 DATA "Mo","Tu","We","Th","Fr","Sa","Su"
510 DATA "January",31,"February",28,"March",31,"April",30
520 DATA "May",31,"June",30,"July",31,"August",31
530 DATA "September",30,"October",31,"November",30,"December",31
