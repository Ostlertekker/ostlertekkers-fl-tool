def channelCount(x=True): return 4
def getGridBitWithLoop(c,i,x=True): return i%4==0
def isChannelMuted(c,x=True): return False
calls=[]
def muteChannel(i, v=-1, g=False): calls.append(("mute",i,g))
def soloChannel(i, v=-1, g=False): calls.append(("solo",i,g))
