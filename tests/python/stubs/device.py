sent=[]
def midiOutSysex(b): sent.append(('sx',b))
def midiOutMsg(m): sent.append(('msg',m))
def isAssigned(): return True
def getPortNumber(): return 1
def findEventID(a,b): return 0xFFFFFFFF
