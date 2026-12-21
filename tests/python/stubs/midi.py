REC_Chan_Mute=1
SONGLENGTH_ABSTICKS=2
PME_System_Safe=4
FromMIDI_Max=1<<30
REC_MIDIController=0
def EncodeRemoteControlID(p,c,cc): return 0

REC_ItemRange=0x10000
REC_Plug_First=0x7000*REC_ItemRange
REC_Plug_Last=REC_Plug_First+0x8000*REC_ItemRange-1
REC_Plug_General_First=REC_Plug_First+0x2000-0x100
REC_Plug_Mute=REC_Plug_General_First
REC_Mixer_First=REC_Plug_General_First+0x40
REC_Mixer_Last=REC_Mixer_First+0x800-1
REC_Mixer_Vol=REC_Mixer_First+0x80
PEAK_LR=2
