playing=False
def isPlaying(): return playing
def isRecording(): return False
def getSongPos(m): return 0
def getLoopMode(): return 0
calls=[]
def start(): calls.append("start")
def stop(): calls.append("stop")
def record(): calls.append("record")
def setLoopMode(): calls.append("loop")
def globalTransport(a,b): calls.append(("global",a))
def setSongPos(p): calls.append(("pos",p))
