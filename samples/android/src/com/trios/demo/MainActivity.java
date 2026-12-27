package com.trios.demo;
import android.app.*; import android.content.*; import android.os.*; import android.view.*; import android.widget.*; import java.util.*;
public class MainActivity extends Activity {
    enum Mark { NONE(""), X("X"), O("O"); final String s; Mark(String s){this.s=s;} }
    private final Mark[] cells=new Mark[9]; private final Button[] buttons=new Button[9]; private TextView status; private EditText name; private int wins,losses; private boolean over;
    private static final int[][] LINES={{0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}};
    @Override protected void onCreate(Bundle b){ super.onCreate(b); setContentView(R.layout.main); status=findViewById(R.id.status); name=findViewById(R.id.name);
        LinearLayout board=findViewById(R.id.board);
        for(int r=0;r<3;r++){ LinearLayout row=new LinearLayout(this); board.addView(row,new LinearLayout.LayoutParams(-1,0,1f));
            for(int c=0;c<3;c++){ final int i=r*3+c; Button k=new Button(this); k.setTextSize(30); k.setOnClickListener(v->play(i)); buttons[i]=k; row.addView(k,new LinearLayout.LayoutParams(0,-1,1f)); } }
        findViewById(R.id.ball).setOnClickListener(v->startActivity(new Intent(this,BallActivity.class).putExtra("count",5))); newGame(null); }
    public void newGame(View v){ Arrays.fill(cells,Mark.NONE); over=false; show(); String n=name.getText().toString().trim(); status.setText(getString(R.string.status,n.isEmpty()?"player":n)); }
    private void show(){ for(int i=0;i<9;i++){ buttons[i].setText(cells[i].s); buttons[i].setTextColor(cells[i]==Mark.X?0xFF1D6FB8:0xFFC0392B);} }
    private Mark winner(){ for(int[] l:LINES) if(cells[l[0]]!=Mark.NONE&&cells[l[0]]==cells[l[1]]&&cells[l[1]]==cells[l[2]]) return cells[l[0]]; return Mark.NONE; }
    private int score(Mark turn,int depth){ Mark w=winner(); if(w==Mark.O) return 10-depth; if(w==Mark.X) return depth-10; int best=turn==Mark.O?-99:99; boolean any=false;
        for(int i=0;i<9;i++) if(cells[i]==Mark.NONE){ any=true; cells[i]=turn; int s=score(turn==Mark.O?Mark.X:Mark.O,depth+1); cells[i]=Mark.NONE; best=turn==Mark.O?Math.max(best,s):Math.min(best,s);} return any?best:0; }
    private void play(int i){ if(over||cells[i]!=Mark.NONE) return; cells[i]=Mark.X; if(!check()){ int best=-100; List<Integer> moves=new ArrayList<>(); for(int k=0;k<9;k++) if(cells[k]==Mark.NONE){ cells[k]=Mark.O; int s=score(Mark.X,0); cells[k]=Mark.NONE; if(s>best){best=s;moves.clear();} if(s==best) moves.add(k);} cells[moves.get(new Random().nextInt(moves.size()))]=Mark.O; check(); } show(); }
    private boolean check(){ Mark w=winner(); boolean full=true; for(Mark m:cells) if(m==Mark.NONE) full=false; if(w==Mark.NONE&&!full) return false; over=true; if(w==Mark.X) wins++; if(w==Mark.O) losses++;
        status.setText(w==Mark.NONE?"Draw":w==Mark.X?"You win!":"I win!"); Toast.makeText(this,String.format("Score %d : %d",wins,losses),Toast.LENGTH_SHORT).show(); return true; }
}
