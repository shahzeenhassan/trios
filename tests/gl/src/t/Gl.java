package t;
import android.app.*;import android.os.*;import android.opengl.*;import android.graphics.*;import java.nio.*;import javax.microedition.khronos.egl.EGLConfig;import javax.microedition.khronos.opengles.GL10;
// OpenGL ES 2.0 checks through GLSurfaceView: shaders, buffers, a Bitmap texture, blending, glReadPixels.
public class Gl extends Activity implements GLSurfaceView.Renderer{
 GLSurfaceView v;int prog,tprog,tex,frames;float ang;FloatBuffer tri,quad;int fails,n;
 void ck(String w,boolean ok){n++;if(!ok){fails++;System.out.println("[GlTests] FAIL "+w);}}
 public void onCreate(Bundle b){super.onCreate(b);v=new GLSurfaceView(this);v.setEGLContextClientVersion(2);v.setRenderer(this);setContentView(v);}
 static int shader(int type,String src){int s=GLES20.glCreateShader(type);GLES20.glShaderSource(s,src);GLES20.glCompileShader(s);int[] ok=new int[1];GLES20.glGetShaderiv(s,GLES20.GL_COMPILE_STATUS,ok,0);if(ok[0]==0)System.out.println("[GlTests] shader: "+GLES20.glGetShaderInfoLog(s));return s;}
 static int program(String vs,String fs){int p=GLES20.glCreateProgram();GLES20.glAttachShader(p,shader(GLES20.GL_VERTEX_SHADER,vs));GLES20.glAttachShader(p,shader(GLES20.GL_FRAGMENT_SHADER,fs));GLES20.glLinkProgram(p);int[] ok=new int[1];GLES20.glGetProgramiv(p,GLES20.GL_LINK_STATUS,ok,0);if(ok[0]==0)System.out.println("[GlTests] link: "+GLES20.glGetProgramInfoLog(p));return p;}
 static FloatBuffer fb(float[] a){FloatBuffer f=ByteBuffer.allocateDirect(a.length*4).order(ByteOrder.nativeOrder()).asFloatBuffer();f.put(a).position(0);return f;}
 public void onSurfaceCreated(GL10 gl,EGLConfig c){System.out.println("[GlTests] "+GLES20.glGetString(GLES20.GL_RENDERER)+" / "+GLES20.glGetString(GLES20.GL_VERSION));
  prog=program("attribute vec4 p;attribute vec3 c;varying vec3 vc;void main(){vc=c;gl_Position=p;}","precision mediump float;varying vec3 vc;void main(){gl_FragColor=vec4(vc,1.0);}");
  tprog=program("uniform mat4 m;attribute vec4 p;attribute vec2 t;varying vec2 vt;void main(){vt=t;gl_Position=m*p;}","precision mediump float;uniform sampler2D s;varying vec2 vt;void main(){gl_FragColor=texture2D(s,vt)*vec4(1.0,1.0,1.0,0.8);}");
  tri=fb(new float[]{-0.9f,-0.9f,1,0,0, 0.9f,-0.9f,0,1,0, 0,0.9f,0,0,1});quad=fb(new float[]{-0.5f,-0.5f,0,1, 0.5f,-0.5f,1,1, 0.5f,0.5f,1,0, -0.5f,0.5f,0,0});
  Bitmap bm=Bitmap.createBitmap(64,64,Bitmap.Config.ARGB_8888);Canvas cv=new Canvas(bm);cv.drawColor(Color.WHITE);Paint pt=new Paint();pt.setColor(Color.rgb(230,120,0));cv.drawCircle(32,32,26,pt);pt.setColor(Color.BLACK);pt.setTextSize(22);cv.drawText("GL",16,40,pt);
  int[] t=new int[1];GLES20.glGenTextures(1,t,0);tex=t[0];GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,tex);GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MIN_FILTER,GLES20.GL_LINEAR);GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MAG_FILTER,GLES20.GL_LINEAR);GLUtils.texImage2D(GLES20.GL_TEXTURE_2D,0,bm,0);
  ck("no error after setup",GLES20.glGetError()==0);}
 public void onSurfaceChanged(GL10 gl,int w,int h){GLES20.glViewport(0,0,w,h);System.out.println("[GlTests] size "+w+"x"+h);}
 public void onDrawFrame(GL10 gl){GLES20.glClearColor(0.15f,0.2f,0.3f,1);GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT);
  GLES20.glUseProgram(prog);int p=GLES20.glGetAttribLocation(prog,"p"),c=GLES20.glGetAttribLocation(prog,"c");tri.position(0);GLES20.glVertexAttribPointer(p,2,GLES20.GL_FLOAT,false,20,tri);tri.position(2);GLES20.glVertexAttribPointer(c,3,GLES20.GL_FLOAT,false,20,tri);GLES20.glEnableVertexAttribArray(p);GLES20.glEnableVertexAttribArray(c);GLES20.glDrawArrays(GLES20.GL_TRIANGLES,0,3);GLES20.glDisableVertexAttribArray(c);
  GLES20.glUseProgram(tprog);float[] m=new float[16];android.opengl.Matrix.setRotateM(m,0,ang,0,0,1);ang+=6;GLES20.glUniformMatrix4fv(GLES20.glGetUniformLocation(tprog,"m"),1,false,m,0);GLES20.glUniform1i(GLES20.glGetUniformLocation(tprog,"s"),0);int qp=GLES20.glGetAttribLocation(tprog,"p"),qt=GLES20.glGetAttribLocation(tprog,"t");
  quad.position(0);GLES20.glVertexAttribPointer(qp,2,GLES20.GL_FLOAT,false,16,quad);quad.position(2);GLES20.glVertexAttribPointer(qt,2,GLES20.GL_FLOAT,false,16,quad);GLES20.glEnableVertexAttribArray(qp);GLES20.glEnableVertexAttribArray(qt);GLES20.glEnable(GLES20.GL_BLEND);GLES20.glBlendFunc(GLES20.GL_SRC_ALPHA,GLES20.GL_ONE_MINUS_SRC_ALPHA);GLES20.glDrawArrays(GLES20.GL_TRIANGLE_FAN,0,4);GLES20.glDisable(GLES20.GL_BLEND);
  frames++;if(frames==3){ByteBuffer px=ByteBuffer.allocateDirect(4).order(ByteOrder.nativeOrder());GLES20.glReadPixels(2,2,1,1,GLES20.GL_RGBA,GLES20.GL_UNSIGNED_BYTE,px);int r=px.get(0)&255,g=px.get(1)&255,bl=px.get(2)&255;ck("corner is the clear colour ("+r+","+g+","+bl+")",Math.abs(r-38)<3&&Math.abs(g-51)<3&&Math.abs(bl-77)<3);ck("no error",GLES20.glGetError()==0);
   System.out.println("[GlTests] GL "+(fails==0?"ALL PASSED":"FAILED")+": "+n+" checks, "+fails+" failures");}
  if(frames%10==0)System.out.println("[GlTests] frame "+frames);}}
