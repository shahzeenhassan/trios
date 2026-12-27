package com.trios.demo;
import android.app.*; import android.content.*; import android.graphics.*; import android.os.*; import android.view.*; import java.util.*;
public class BallActivity extends Activity {
    static class Ball { float x,y,dx,dy; int color; }
    static class BallView extends View { final List<Ball> balls=new ArrayList<>(); final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG); final Random r=new Random(); int frames;
        BallView(Context c,int n){ super(c); for(int i=0;i<n;i++) add(80+i*40,100+i*30); }
        void add(float x,float y){ Ball b=new Ball(); b.x=x; b.y=y; b.dx=r.nextFloat()*6-3; b.dy=r.nextFloat()*6-3; b.color=Color.rgb(60+r.nextInt(180),60+r.nextInt(180),60+r.nextInt(180)); balls.add(b); }
        @Override protected void onDraw(Canvas c){ c.drawColor(0xFF10202B); for(Ball b:balls){ p.setColor(b.color); c.drawCircle(b.x,b.y,20,p); b.x+=b.dx; b.y+=b.dy; if(b.x<20||b.x>getWidth()-20) b.dx=-b.dx; if(b.y<20||b.y>getHeight()-20) b.dy=-b.dy; }
            p.setColor(Color.WHITE); p.setTextSize(16); c.drawText(balls.size()+" balls. Touch to add. Frame "+(++frames),16,30,p); }
        @Override public boolean onTouchEvent(MotionEvent e){ if(e.getAction()==MotionEvent.ACTION_DOWN) add(e.getX(),e.getY()); return true; } }
    private final Handler h=new Handler(Looper.getMainLooper()); private boolean on;
    @Override protected void onCreate(Bundle b){ super.onCreate(b); setTitle("Bouncing balls"); final BallView v=new BallView(this,getIntent().getIntExtra("count",1)); setContentView(v); on=true;
        h.postDelayed(new Runnable(){ public void run(){ if(!on) return; v.invalidate(); h.postDelayed(this,33);} },33); }
    @Override protected void onDestroy(){ on=false; super.onDestroy(); }
}
