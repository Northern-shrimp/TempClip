using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
class ClipIcon {
 static Graphics g;
 static Color C(string hex){return ColorTranslator.FromHtml("#"+hex);}
 static void Box(float x,float y,float w,float h,float r,string top,string bottom){
  using(var p=new GraphicsPath())
  using(var b=new LinearGradientBrush(new RectangleF(x-1,y-1,w+2,h+2),C(top),C(bottom),75f)){
   float d=r*2;
   p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
   p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);
   p.CloseFigure();g.FillPath(b,p);
  }
 }
 static void Stroke(float width,string color,params PointF[] points){
  using(var pen=new Pen(C(color),width)){
   pen.StartCap=pen.EndCap=LineCap.Round;pen.LineJoin=LineJoin.Round;
   g.DrawLines(pen,points);
  }
 }
 static byte[] Render(int n){
  using(var bmp=new Bitmap(n,n))
  using(g=Graphics.FromImage(bmp)){
   g.SmoothingMode=SmoothingMode.AntiAlias;
   g.PixelOffsetMode=PixelOffsetMode.HighQuality;
   g.ScaleTransform(n/256f,n/256f);
   bool tiny=n<=24;
   Box(18,28,202,220,34,"087D7B","064754");
   Box(18,24,202,216,34,"20C4AB","007576");
   if(!tiny)Box(43,61,154,160,17,"9CEADF","65C7BD");
   Box(39,51,156,160,16,"FFFFFF","E7F7F7");
   Box(68,29,100,40,13,"026E70","005C67");
   Box(92,6,52,48,24,"FFDB77","FFAE32");
   if(!tiny)Box(108,14,20,20,10,"80542B","B57422");
   Box(71,26,94,36,12,"FFDF80","FFAE32");
   Stroke(tiny?16:12,"087A7C",new PointF(67,94),new PointF(161,94));
   Stroke(tiny?16:12,"087A7C",new PointF(67,128),new PointF(124,128));
   if(!tiny)Stroke(12,"61BEB4",new PointF(67,162),new PointF(101,162));
   Box(125,127,124,124,62,"12566D","082C44");
   Box(137,139,100,100,50,"FFDF79","FFAF32");
   Stroke(tiny?16:12,"10374B",new PointF(187,160),new PointF(187,189),new PointF(209,202));
   using(var ms=new MemoryStream()){bmp.Save(ms,ImageFormat.Png);return ms.ToArray();}
  }
 }
 static void Main(){
  int[] sizes={16,20,24,32,40,48,64,96,128,256};
  using(var output=new BinaryWriter(File.Create("TempClip.ico"))){
   output.Write((short)0);output.Write((short)1);output.Write((short)sizes.Length);
   int offset=6+16*sizes.Length;
   foreach(int n in sizes){
    var bytes=Render(n);
    if(n==256)File.WriteAllBytes("TempClip.png",bytes);
    output.Write((byte)n);output.Write((byte)n);output.Write((short)0);
    output.Write((short)1);output.Write((short)32);output.Write(bytes.Length);output.Write(offset);
    long pos=output.BaseStream.Position;output.BaseStream.Position=offset;
    output.Write(bytes);offset+=bytes.Length;output.BaseStream.Position=pos;
   }
  }
 }
}
