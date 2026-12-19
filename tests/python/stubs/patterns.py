def getPatternLength(n): return 16
def patternNumber(): return 1
cur=1; empty={3}
def patternCount(): return 5
def isPatternDefault(i): return i in empty
def jumpToPattern(i):
    global cur; cur=i
def patternNumber(): return cur
