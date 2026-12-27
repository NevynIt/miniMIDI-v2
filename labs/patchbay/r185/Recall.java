package org.minimidi.crossing;
import static org.minimidi.crossing.Engine.*;
import static org.minimidi.crossing.Probe.*;
class Recall {
 public static void main(String[] args)throws Exception{
    require(font(file("TimGM6mb.sf2")) && bank(file("Pocket.pcm")));
    for(String name:args){
      require(open(file(name),0,null,0));
      int[] v=state();
      System.out.println(new java.io.File(name).getName()+" enabled="+v[1]+" playing="+v[6]+" count="+v[344]+" chain="+v[345]+" lengths="+v[346]+","+v[350]+" patch="+v[256]+" tape="+v[14]);
      require(v[1]==0 && v[6]==0 && v[344]==5 && v[345]==2304 && v[346]==8 && v[350]==16);
      require(v[256]==(name.endsWith("AAEEA.mmp")?56:57));
    }
 }
}
