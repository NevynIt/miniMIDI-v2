package org.minimidi.crossing;
import static org.minimidi.crossing.Engine.*;
import static org.minimidi.crossing.Probe.*;
class Exchange179 {
 public static void main(String[] args)throws Exception{
    require(font(file("TimGM6mb.sf2")) && bank(file("Pocket.pcm")));
    if(args.length==0){
      require(replay(file("Crossing.mmp"))==0);
      for(int i=0;i<3;i++)write("bank-"+new String[]{"events.bin","take.pcm","After.mmp"}[i],result(i));
      require(open(file("Glass-Harbour.mmp"),0,null,0));
      call(10,1,56,0);
      call(35,0,8,0);call(35,4,16,0);call(34,2304,5,0);
      write("Chain.mmp",save());
    }else{
      require(open(file("ChainBack.mmp"),0,null,0));
      int[] v=state();
      require(v[344]==5 && v[345]==2304 && v[346]==8 && v[350]==16 && v[256]==57 && v[1]==0);
      System.out.println("Android JNI -> RP -> Android JNI AAEEA, 8/16 and Violin -> Viola stopped OK");
    }
 }
}
