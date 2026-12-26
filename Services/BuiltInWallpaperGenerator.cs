using System.IO;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace XCustomizer.Services;

internal static class BuiltInWallpaperGenerator
{
    private const int W = 1920, H = 1080;
    private const int OutputW = 3840, OutputH = 2160;

    public static void EnsureGenerated(string folder)
    {
        Directory.CreateDirectory(folder);
        (string file, Action<DrawingContext, Random> draw)[] scenes =
        [
            ("01_Mountain_Dusk.jpg", Mountain),
            ("02_Aurora_Pines.jpg", Aurora),
            ("03_Sakura_Night.jpg", Sakura),
            ("04_Ocean_Horizon.jpg", Ocean),
            ("05_Neon_Rain.jpg", Neon),
            ("06_Amber_Valley.jpg", Amber),
            ("07_Moonlit_Ridge.jpg", Moon),
            ("08_Cosmic_Bloom.jpg", Cosmic),
            ("09_Alpine_Morning.jpg", AlpineMorning),
            ("10_Redwood_Mist.jpg", RedwoodMist),
            ("11_Desert_Dunes.jpg", DesertDunes),
            ("12_Storm_Coast.jpg", StormCoast),
            ("13_Jade_Rainforest.jpg", JadeRainforest),
            ("14_Cloud_Citadel.jpg", CloudCitadel),
            ("15_Arctic_Glass.jpg", ArcticGlass),
            ("16_Moon_Garden.jpg", MoonGarden),
            ("17_Violet_Canyon.jpg", VioletCanyon),
            ("18_Tropical_Dawn.jpg", TropicalDawn),
            ("19_Frozen_Lake.jpg", FrozenLake),
            ("20_Copper_Forest.jpg", CopperForest),
            ("21_Cloud_Ocean.jpg", CloudOcean),
            ("22_Crimson_Sky.jpg", CrimsonSky),
            ("23_Blue_Fjord.jpg", BlueFjord),
            ("24_Golden_Field.jpg", GoldenField)
        ];
        foreach (var scene in scenes)
        {
            string path = Path.Combine(folder, scene.file);
            if (File.Exists(path)) continue;
            try { Render(path, scene.draw, scene.file.GetHashCode(StringComparison.Ordinal)); }
            catch (Exception ex) { StartupDiagnostics.Write($"Wallpaper generation: {scene.file}", ex); throw new InvalidOperationException($"Failed to generate built-in wallpaper {scene.file}.", ex); }
        }
    }

    private static void Render(string path, Action<DrawingContext, Random> draw, int seed)
    {
        var visual = new DrawingVisual();
        using (var dc = visual.RenderOpen()) draw(dc, new Random(seed));
        visual.Transform = new ScaleTransform(OutputW / (double)W, OutputH / (double)H);
        var bitmap = new RenderTargetBitmap(OutputW, OutputH, 96, 96, PixelFormats.Pbgra32);
        bitmap.Render(visual);
        var encoder = new JpegBitmapEncoder { QualityLevel = 96 };
        encoder.Frames.Add(BitmapFrame.Create(bitmap));
        using var output = File.Create(path);
        encoder.Save(output);
    }

    private static LinearGradientBrush Bg(Color top, Color mid, Color bottom)
    {
        var b = new LinearGradientBrush();
        b.StartPoint = new Point(.5, 0); b.EndPoint = new Point(.5, 1);
        b.GradientStops.Add(new GradientStop(top, 0));
        b.GradientStops.Add(new GradientStop(mid, .55));
        b.GradientStops.Add(new GradientStop(bottom, 1));
        return b;
    }

    private static void Poly(DrawingContext dc, Brush brush, params Point[] p)
    {
        var g = new StreamGeometry();
        using (var c = g.Open()) { c.BeginFigure(p[0], true, true); c.PolyLineTo(p.Skip(1).ToArray(), true, true); }
        g.Freeze(); dc.DrawGeometry(brush, null, g);
    }

    private static void Grain(DrawingContext dc, Random r, int count, Color color)
    {
        for (int i = 0; i < count; i++)
        {
            byte a = (byte)r.Next(4, 20);
            dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(a, color.R, color.G, color.B)), null,
                new Point(r.NextDouble() * W, r.NextDouble() * H), .7 + r.NextDouble(), .7 + r.NextDouble());
        }
    }

    private static void Stars(DrawingContext dc, Random r, int count)
    {
        for (int i = 0; i < count; i++)
        {
            double s = .7 + r.NextDouble() * 2.5;
            dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)r.Next(90, 235), 225, 238, 255)), null,
                new Point(r.NextDouble() * W, r.NextDouble() * 1000), s, s);
        }
    }

    private static void Trees(DrawingContext dc, Random r, int count, Color color)
    {
        var brush = new SolidColorBrush(color);
        for (int i = 0; i < count; i++)
        {
            double x = r.NextDouble() * W, h = 100 + r.NextDouble() * 170, w = h * .38, y = H;
            Poly(dc, brush, new Point(x, y-h), new Point(x-w, y-h*.36), new Point(x-w*.48, y-h*.4),
                new Point(x-w*.78, y-h*.08), new Point(x+w*.78, y-h*.08), new Point(x+w*.48, y-h*.4), new Point(x+w, y-h*.36));
        }
    }

    private static void Mountain(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(19,27,56), Color.FromRgb(100,65,101), Color.FromRgb(237,139,105)), null, new Rect(0,0,W,H));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(190,255,207,166)), null, new Point(1900,470),145,145);
        Poly(dc,new SolidColorBrush(Color.FromRgb(47,51,80)),new Point(0,1030),new Point(470,460),new Point(830,820),new Point(1310,330),new Point(1770,850),new Point(2200,500),new Point(W,980),new Point(W,H),new Point(0,H));
        Poly(dc,new SolidColorBrush(Color.FromRgb(17,31,49)),new Point(0,1220),new Point(480,850),new Point(900,1190),new Point(1420,750),new Point(1880,1190),new Point(W,900),new Point(W,H),new Point(0,H));
        Trees(dc,r,95,Color.FromRgb(7,22,32)); Grain(dc,r,9000,Color.FromRgb(245,190,166));
    }

    private static void Aurora(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(3,13,31),Color.FromRgb(8,47,61),Color.FromRgb(9,18,35)),null,new Rect(0,0,W,H));
        Stars(dc,r,650);
        for(int i=0;i<8;i++){var g=new StreamGeometry();using(var c=g.Open()){c.BeginFigure(new Point(-100,500+i*22),false,false);c.BezierTo(new Point(700,120+i*18),new Point(1500,730-i*14),new Point(2660,270+i*19),true,false);}dc.DrawGeometry(null,new Pen(new SolidColorBrush(Color.FromArgb((byte)(35+i*5),60,240,194)),70-i*5),g);}
        Poly(dc,new SolidColorBrush(Color.FromRgb(7,25,36)),new Point(0,1110),new Point(450,780),new Point(900,1120),new Point(1450,700),new Point(1900,1110),new Point(W,800),new Point(W,H),new Point(0,H));
        Trees(dc,r,130,Color.FromRgb(3,16,24)); Grain(dc,r,9000,Color.FromRgb(100,240,210));
    }

    private static void Sakura(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(22,20,50),Color.FromRgb(93,49,89),Color.FromRgb(221,119,135)),null,new Rect(0,0,W,H));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(220,255,222,210)),null,new Point(1870,410),128,128);
        Stars(dc,r,300);
        var branch=new Pen(new SolidColorBrush(Color.FromRgb(35,25,42)),26);
        dc.DrawLine(branch,new Point(-70,1260),new Point(800,330)); dc.DrawLine(new Pen(branch.Brush,15),new Point(360,820),new Point(40,510)); dc.DrawLine(new Pen(branch.Brush,14),new Point(560,690),new Point(900,270));
        for(int i=0;i<2200;i++){double s=2+r.NextDouble()*8;dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)r.Next(60,200),255,(byte)r.Next(135,195),(byte)r.Next(165,225))),null,new Point(r.NextDouble()*W,r.NextDouble()*1100),s,s*.65);}
        Poly(dc,new SolidColorBrush(Color.FromRgb(25,21,40)),new Point(0,1280),new Point(W,1190),new Point(W,H),new Point(0,H)); Grain(dc,r,8000,Color.FromRgb(255,175,205));
    }

    private static void Ocean(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(18,48,76),Color.FromRgb(52,119,145),Color.FromRgb(7,28,51)),null,new Rect(0,0,W,H));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(220,255,220,172)),null,new Point(1780,470),118,118);
        dc.DrawRectangle(new LinearGradientBrush(Color.FromArgb(150,241,165,130),Color.FromArgb(0,241,165,130),90),null,new Rect(0,700,W,180));
        dc.DrawRectangle(Bg(Color.FromRgb(24,83,108),Color.FromRgb(9,46,74),Color.FromRgb(3,18,36)),null,new Rect(0,760,W,680));
        for(int i=0;i<850;i++){double x=r.NextDouble()*W,y=780+r.NextDouble()*640,len=20+r.NextDouble()*190;dc.DrawLine(new Pen(new SolidColorBrush(Color.FromArgb((byte)r.Next(15,80),150,208,223)),1+r.NextDouble()*2),new Point(x,y),new Point(x+len,y+2));}
        Grain(dc,r,9000,Color.FromRgb(115,190,220));
    }

    private static void Neon(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(7,10,28),Color.FromRgb(36,18,55),Color.FromRgb(7,15,30)),null,new Rect(0,0,W,H));
        for(int i=0;i<44;i++){double x=i*62-20,w=32+r.NextDouble()*60,h=180+r.NextDouble()*690;dc.DrawRectangle(new SolidColorBrush(Color.FromRgb(13,19,39)),null,new Rect(x,1150-h,w,h+290));for(double y=1160-h;y<1130;y+=36)for(double xx=x+8;xx<x+w-5;xx+=22)if(r.NextDouble()>.35)dc.DrawRectangle(new SolidColorBrush(Color.FromArgb((byte)r.Next(60,190),75, (byte)r.Next(100,220),255)),null,new Rect(xx,y,7,13));}
        dc.DrawRectangle(Bg(Color.FromRgb(10,16,30),Color.FromRgb(28,18,46),Color.FromRgb(8,12,24)),null,new Rect(0,1120,W,320));
        for(int i=0;i<40;i++){double x=r.NextDouble()*W;dc.DrawLine(new Pen(new SolidColorBrush(Color.FromArgb(95,240,48,145)),2),new Point(x,1120),new Point(x+r.Next(-100,100),1440));}
        Grain(dc,r,8500,Color.FromRgb(190,90,220));
    }

    private static void Amber(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(42,28,48),Color.FromRgb(171,93,65),Color.FromRgb(239,180,108)),null,new Rect(0,0,W,H));
        dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(210,255,211,150)),null,new Point(620,500),126,126);
        Poly(dc,new SolidColorBrush(Color.FromRgb(102,62,58)),new Point(0,990),new Point(390,590),new Point(770,930),new Point(1200,510),new Point(1700,940),new Point(2150,560),new Point(W,950),new Point(W,H),new Point(0,H));
        Poly(dc,new SolidColorBrush(Color.FromRgb(48,39,47)),new Point(0,1170),new Point(480,900),new Point(940,1180),new Point(1400,820),new Point(1900,1200),new Point(W,920),new Point(W,H),new Point(0,H));
        Trees(dc,r,85,Color.FromRgb(29,31,38)); Grain(dc,r,8500,Color.FromRgb(255,190,128));
    }

    private static void Moon(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(4,12,29),Color.FromRgb(20,40,69),Color.FromRgb(28,46,64)),null,new Rect(0,0,W,H));
        Stars(dc,r,800); dc.DrawEllipse(new SolidColorBrush(Color.FromRgb(205,220,232)),null,new Point(1960,340),100,100);
        Poly(dc,new SolidColorBrush(Color.FromRgb(45,63,82)),new Point(0,1070),new Point(550,420),new Point(930,850),new Point(1410,300),new Point(1840,830),new Point(2250,430),new Point(W,920),new Point(W,H),new Point(0,H));
        Poly(dc,new SolidColorBrush(Color.FromRgb(13,29,44)),new Point(0,1210),new Point(450,870),new Point(920,1200),new Point(1370,760),new Point(1900,1190),new Point(W,850),new Point(W,H),new Point(0,H));
        Trees(dc,r,150,Color.FromRgb(4,17,30)); Grain(dc,r,9000,Color.FromRgb(160,194,225));
    }

    private static void Cosmic(DrawingContext dc, Random r)
    {
        dc.DrawRectangle(Bg(Color.FromRgb(8,7,32),Color.FromRgb(46,18,78),Color.FromRgb(12,19,49)),null,new Rect(0,0,W,H));
        Stars(dc,r,1200);
        for(int i=0;i<18;i++){double radius=75+i*29;dc.DrawEllipse(null,new Pen(new SolidColorBrush(Color.FromArgb((byte)(12+i), (byte)(100+i*5),75,235)),19),new Point(1280,710),radius,radius*.72);}
        for(int i=0;i<1200;i++){double a=r.NextDouble()*Math.PI*2,rad=80+r.NextDouble()*900,s=1+r.NextDouble()*4;dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)r.Next(60,180),(byte)r.Next(90,220),(byte)r.Next(80,200),255)),null,new Point(1280+Math.Cos(a)*rad,710+Math.Sin(a)*rad*.68),s,s);}
        Grain(dc,r,9000,Color.FromRgb(155,130,255));
    }

    private static void AlpineMorning(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(17,38,69),Color.FromRgb(106,151,174),Color.FromRgb(247,190,143),Color.FromRgb(225,235,235),0);
    private static void RedwoodMist(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(8,24,31),Color.FromRgb(30,65,66),Color.FromRgb(100,119,99),Color.FromRgb(115,151,108),1);
    private static void DesertDunes(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(47,30,54),Color.FromRgb(188,104,75),Color.FromRgb(250,193,128),Color.FromRgb(194,111,76),2);
    private static void StormCoast(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(9,18,35),Color.FromRgb(42,59,76),Color.FromRgb(112,101,93),Color.FromRgb(80,130,151),3);
    private static void JadeRainforest(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(8,35,42),Color.FromRgb(29,91,75),Color.FromRgb(9,32,31),Color.FromRgb(45,142,91),4);
    private static void CloudCitadel(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(46,68,112),Color.FromRgb(142,159,190),Color.FromRgb(247,193,158),Color.FromRgb(97,112,151),5);
    private static void ArcticGlass(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(3,18,39),Color.FromRgb(7,57,72),Color.FromRgb(13,35,54),Color.FromRgb(93,220,210),6);
    private static void MoonGarden(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(8,12,34),Color.FromRgb(35,42,76),Color.FromRgb(85,59,91),Color.FromRgb(191,147,211),7);

    private static void Atmosphere(DrawingContext dc, Random r, Color top, Color mid, Color bottom, Color accent, int variant)
    {
        dc.DrawRectangle(Bg(top,mid,bottom),null,new Rect(0,0,W,H));
        if (variant is 0 or 2 or 5) dc.DrawEllipse(new SolidColorBrush(Color.FromArgb(210,255,225,184)),null,new Point(1500,350),105,105);
        if (variant is 6 or 7) Stars(dc,r,650);
        if (variant == 1)
        {
            for(int i=0;i<17;i++){double x=i*125-30,w=28+r.NextDouble()*60;dc.DrawRectangle(new SolidColorBrush(Color.FromArgb((byte)110,8,28,25)),null,new Rect(x,0,w,H));}
            for(int i=0;i<22;i++){double x=r.NextDouble()*W,y=200+r.NextDouble()*600,rad=70+r.NextDouble()*130;dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)45,accent.R,accent.G,accent.B)),null,new Point(x,y),rad,rad*.48);}
        }
        else if (variant == 2)
        {
            Poly(dc,new SolidColorBrush(Color.FromRgb(194,111,76)),new Point(0,760),new Point(360,650),new Point(760,770),new Point(1180,590),new Point(1560,760),new Point(W,600),new Point(W,H),new Point(0,H));
            Poly(dc,new SolidColorBrush(Color.FromRgb(91,49,49)),new Point(0,1030),new Point(520,850),new Point(1040,1030),new Point(1510,830),new Point(W,980),new Point(W,H),new Point(0,H));
        }
        else if (variant == 3)
        {
            for(int i=0;i<50;i++){double x=r.NextDouble()*W,y=100+r.NextDouble()*400,rad=35+r.NextDouble()*80;dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)22,4,12,25)),null,new Point(x,y),rad*1.6,rad*.6);}
            dc.DrawRectangle(Bg(Color.FromRgb(47,91,111),Color.FromRgb(13,40,61),Color.FromRgb(3,15,30)),null,new Rect(0,700,W,380));
        }
        else if (variant == 4)
        {
            dc.DrawRectangle(new LinearGradientBrush(Color.FromArgb(0,180,245,206),Color.FromArgb(95,174,225,184),90),null,new Rect(0,300,W,580));
            for(int i=0;i<900;i++){double x=r.NextDouble()*W,y=r.NextDouble()*H,s=2+r.NextDouble()*7;dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)r.Next(20,90),accent.R,accent.G,accent.B)),null,new Point(x,y),s,s*.55);}
        }
        else if (variant == 5)
        {
            for(int i=0;i<65;i++){double x=r.NextDouble()*W,y=300+r.NextDouble()*540,rad=35+r.NextDouble()*95;dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)40,245,236,229)),null,new Point(x,y),rad*1.5,rad*.55);}
            Poly(dc,new SolidColorBrush(Color.FromRgb(70,80,113)),new Point(420,820),new Point(710,680),new Point(950,720),new Point(1160,590),new Point(1470,690),new Point(1700,850),new Point(1510,990),new Point(720,1000));
            for(int i=0;i<5;i++){double x=780+i*150,h=160+r.NextDouble()*150;dc.DrawRectangle(new SolidColorBrush(Color.FromRgb(43,54,83)),null,new Rect(x,710-h,55,h+190));}
        }
        else if (variant == 6)
        {
            for(int i=0;i<8;i++){var g=new StreamGeometry();using(var p=g.Open()){p.BeginFigure(new Point(-100,350+i*25),false,false);p.BezierTo(new Point(520,60+i*20),new Point(1310,680-i*14),new Point(2100,230+i*23),true,false);}dc.DrawGeometry(null,new Pen(new SolidColorBrush(Color.FromArgb((byte)(30+i*5),accent.R,accent.G,accent.B)),48-i*4),g);}
        }
        else if (variant == 7)
        {
            for(int i=0;i<180;i++){double x=r.NextDouble()*W,y=620+r.NextDouble()*380,s=5+r.NextDouble()*13;dc.DrawEllipse(new SolidColorBrush(Color.FromArgb((byte)r.Next(80,190),accent.R,accent.G,accent.B)),null,new Point(x,y),s,s*.8);}
        }

        Poly(dc,new SolidColorBrush(Color.FromArgb((byte)180,12,24,38)),new Point(0,850),new Point(360,620),new Point(720,850),new Point(1120,520),new Point(1500,850),new Point(1840,600),new Point(W,820),new Point(W,H),new Point(0,H));
        Poly(dc,new SolidColorBrush(Color.FromArgb((byte)230,5,17,29)),new Point(0,1010),new Point(420,830),new Point(880,1040),new Point(1330,790),new Point(1710,1010),new Point(W,850),new Point(W,H),new Point(0,H));
        if (variant is 0 or 1 or 4 or 6) Trees(dc,r,variant==1?190:130,Color.FromRgb(5,22,28));
        for(int i=0;i<1800;i++){double x=r.NextDouble()*W,y=650+r.NextDouble()*420,len=12+r.NextDouble()*110;dc.DrawLine(new Pen(new SolidColorBrush(Color.FromArgb((byte)r.Next(8,38),accent.R,accent.G,accent.B)),1),new Point(x,y),new Point(x+len,y+1));}
        Grain(dc,r,24000,accent);
    }


    private static void VioletCanyon(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(17,12,43),Color.FromRgb(89,52,119),Color.FromRgb(231,132,142),Color.FromRgb(188,119,255),7);
    private static void TropicalDawn(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(8,38,47),Color.FromRgb(31,119,111),Color.FromRgb(244,181,125),Color.FromRgb(75,210,157),4);
    private static void FrozenLake(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(5,24,51),Color.FromRgb(62,115,153),Color.FromRgb(211,226,229),Color.FromRgb(150,221,255),6);
    private static void CopperForest(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(43,20,30),Color.FromRgb(150,70,53),Color.FromRgb(244,164,92),Color.FromRgb(231,133,73),1);
    private static void CloudOcean(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(38,76,116),Color.FromRgb(135,180,197),Color.FromRgb(237,217,190),Color.FromRgb(130,205,224),5);
    private static void CrimsonSky(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(34,12,39),Color.FromRgb(151,47,72),Color.FromRgb(248,145,98),Color.FromRgb(246,90,116),3);
    private static void BlueFjord(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(3,19,43),Color.FromRgb(21,83,115),Color.FromRgb(124,179,187),Color.FromRgb(91,197,225),6);
    private static void GoldenField(DrawingContext dc, Random r) => Atmosphere(dc,r,Color.FromRgb(61,40,47),Color.FromRgb(181,116,75),Color.FromRgb(251,204,127),Color.FromRgb(244,179,89),2);

}
