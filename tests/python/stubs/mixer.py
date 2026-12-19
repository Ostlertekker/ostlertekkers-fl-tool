def getCurrentTempo(): return 150000
calls=[]
def muteTrack(i): calls.append(("mxmute",i))
def soloTrack(i): calls.append(("mxsolo",i))
