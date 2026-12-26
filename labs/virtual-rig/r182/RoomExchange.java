package org.minimidi.crossing;
import static org.minimidi.crossing.Engine.*;
import static org.minimidi.crossing.Probe.*;
class RoomExchange {
 public static void main(String[] args)throws Exception{
    require(font(file("TimGM6mb.sf2")) && bank(file("Pocket.pcm")));
    require(open(file("Room.mmp"),0,null,0));
    int[] v=state();
    require(v[344]==5 && v[345]==2304 && v[346]==8 && v[350]==16 && v[256]==56 && v[320]==0 && v[14]==2 && v[37]==1 && v[1]==0 && v[6]==0 && v[15]==0);
    call(0,1,0,0);call(5,1,0,0);require(peak(100)>0);
    call(5,0,0,0);call(9,0,0,0);call(5,1,0,0);require(peak(100)>0);call(5,0,0,0);
    call(10,1,57,0);
    write("AndroidRoom.mmp",save());
    System.out.println("Pinned Android JNI recovered AAEEA, 8/16, mix, Violin, both audible takes. Undo + Viola saved.");
 }
}
