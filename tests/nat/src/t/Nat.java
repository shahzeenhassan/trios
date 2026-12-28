package t;
import android.app.*;import android.os.*;import android.widget.*;
// Native-code (JNI) checks: Java calling ARM64 code in libnat.so and back.
public class Nat extends Activity{
 static{System.loadLibrary("nat");}
 static native int add(int a,int b);static native long mul(long a,long b);static native double mix(float a,double b,int c,float d,double e,long f,float g,double h,float i,double j,int k);
 static native String hello(String who);static native int sum(int[] a);static native byte[] bytes(int n);native int callback(int x);static native String regd(int x);static native boolean thrower();static native String cpu();
 int base=100;String tag="obj";static int sfield=5;
 int twice(int x){return 2*x+base;}static String join(String a,int b,double c){return a+":"+b+":"+c;}
 static int n,fails;static StringBuilder out=new StringBuilder();
 static void ck(String w,Object got,Object want){n++;boolean ok=got==null?want==null:got.equals(want);if(!ok){fails++;out.append("FAIL ").append(w).append(": got ").append(got).append(", want ").append(want).append('\n');System.out.println("[NatTests] FAIL "+w+": got "+got+" want "+want);}}
 public void onCreate(Bundle b){super.onCreate(b);try{run();}catch(Throwable e){fails++;n++;out.append("CRASH ").append(e).append('\n');System.out.println("[NatTests] CRASH "+e);}
  String res=(fails==0?"ALL PASSED":"FAILED")+": "+n+" checks, "+fails+" failures";System.out.println("[NatTests] NATIVE "+res);TextView t=new TextView(this);t.setText(res+"\n"+out);setContentView(t);}
 void run(){ck("add",add(40,2),42);ck("mul",mul(123456789L,1000L),123456789000L);ck("mix",mix(1.5f,2.25,3,4.5f,5.5,6L,7.5f,8.5,9.5f,10.5,11),1.5+2.25+3+4.5+5.5+6+7.5+8.5+9.5+10.5+11);
  ck("string",hello("TriOS"),"Hello, TriOS! (5 chars)");ck("array",sum(new int[]{1,2,3,4,5,1000}),1015);byte[] bs=bytes(5);ck("new array",bs.length+":"+bs[4],"5:16");
  ck("callback",callback(7),114+3);ck("registered",regd(9),"reg 9 obj 5");boolean caught=false;try{thrower();}catch(IllegalStateException e){caught=e.getMessage().equals("from native");}ck("exception",caught,true);ck("cpu",cpu(),"aarch64 ok");}}
