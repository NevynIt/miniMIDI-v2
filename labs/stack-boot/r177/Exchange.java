package org.minimidi.crossing;
import java.nio.file.*;
public class Exchange {
 public static void main(String[] args)throws Exception{
  if(!Engine.open(Files.readAllBytes(Paths.get(args[0])),0,null,0))throw new Error(Engine.message());
  int[] s=Engine.state();
  if(s[19]!=3||s[14]!=2||s[36]!=9||s[1]!=0||s[6]!=0)throw new Error("state");
  byte[] data=Engine.save();
  Files.write(Paths.get(args[1]),data);
  System.out.println("Android 121a2e1 JNI host opened board simulation generation 3 stopped, take 2, 9 events, exported "+data.length);
 }
}
