package org.minimidi.crossing;
import static org.minimidi.crossing.Engine.*;
import static org.minimidi.crossing.Probe.*;
class Exchange {
 public static void main(String[] args)throws Exception{
    require(font(file("TimGM6mb.sf2")) && bank(file("Pocket.pcm")));
    require(open(file("AAEEA.mmp"),0,null,0));
    int[] v=state();
    require(v[344]==5 && v[345]==2304 && v[346]==8 && v[350]==16 && v[256]==56 && v[1]==0);
    call(10,1,57,0);
    write("Android.mmp",save());
    System.out.println("Pinned Android JNI reopened WASM AAEEA with Violin, saved Viola");
 }
}
