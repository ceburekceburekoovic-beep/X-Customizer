using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Media3D;
using System.Windows.Threading;
using XCustomizer.Services;

namespace XCustomizer;

/// <summary>A real WPF 3D desktop scene: procedural terrain, road, mountains, trees and a moving camera.</summary>
public sealed class Desktop3DSceneWindow : Window
{
    private readonly PerspectiveCamera _camera;
    private readonly DispatcherTimer _timer;
    private readonly List<TreeSway> _trees = new();
    private readonly Random _random = new(731);
    private double _time;
    private readonly string _sceneName;

    private sealed record TreeSway(AxisAngleRotation3D Rotation, double Phase, double Amount);

    public event Action<string>? HostingFailed;

    public Desktop3DSceneWindow(string sceneName)
    {
        _sceneName = sceneName;
        Title = "X-Customizer 3D Desktop Scene";
        WindowStyle = WindowStyle.None;
        ResizeMode = ResizeMode.NoResize;
        ShowInTaskbar = false;
        ShowActivated = false;
        Topmost = false;
        Width = SystemParameters.PrimaryScreenWidth;
        Height = SystemParameters.PrimaryScreenHeight;
        Background = Brushes.Black;

        _camera = new PerspectiveCamera
        {
            Position = new Point3D(0, 4.7, 23),
            LookDirection = new Vector3D(0, -0.13, -1),
            UpDirection = new Vector3D(0, 1, 0),
            FieldOfView = 58
        };

        var viewport = new Viewport3D { Camera = _camera, IsHitTestVisible = false, ClipToBounds = true };
        var root = BuildScene(sceneName);
        viewport.Children.Add(new ModelVisual3D { Content = root });

        var backdrop = new Grid { IsHitTestVisible = false };
        backdrop.Background = sceneName switch
        {
            "Aurora Forest" => new LinearGradientBrush(Color.FromRgb(3,14,30), Color.FromRgb(5,48,53), 90),
            "Moonlit Ridge" => new LinearGradientBrush(Color.FromRgb(5,10,31), Color.FromRgb(34,45,73), 90),
            _ => new LinearGradientBrush(Color.FromRgb(9,24,34), Color.FromRgb(46,76,67), 90)
        };
        backdrop.Children.Add(viewport);
        Content = backdrop;

        _timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(33) };
        _timer.Tick += (_, _) => Animate();
        Loaded += (_, _) => _timer.Start();
        Closed += (_, _) => _timer.Stop();
        SourceInitialized += (_, _) =>
        {
            if (!DesktopLayerHost.Attach(this, aboveOtherLayers: false, out string error))
            {
                HostingFailed?.Invoke(error);
                Close();
            }
        };
    }

    private Model3DGroup BuildScene(string sceneName)
    {
        Color ground = sceneName == "Moonlit Ridge" ? Color.FromRgb(17,31,48) : Color.FromRgb(12,39,31);
        Color foliage = sceneName == "Aurora Forest" ? Color.FromRgb(12,74,67)
            : sceneName == "Moonlit Ridge" ? Color.FromRgb(24,49,76) : Color.FromRgb(18,65,43);
        Color mountain = sceneName == "Moonlit Ridge" ? Color.FromRgb(43,65,91) : Color.FromRgb(29,53,56);

        var root = new Model3DGroup();
        root.Children.Add(new AmbientLight(Color.FromRgb(125,143,158)));
        root.Children.Add(new DirectionalLight(Color.FromRgb(225,235,240), new Vector3D(-.4,-1,-.35)));
        root.Children.Add(new DirectionalLight(Color.FromRgb(65,105,125), new Vector3D(.7,-.2,.6)));

        var terrain = new MeshGeometry3D();
        AddQuad(terrain, new Point3D(-55,-.25,45), new Point3D(55,-.25,45), new Point3D(55,-.25,-175), new Point3D(-55,-.25,-175));
        root.Children.Add(Model(terrain, ground));

        var road = new MeshGeometry3D();
        AddQuad(road, new Point3D(-4.3,-.18,45), new Point3D(4.3,-.18,45), new Point3D(4.3,-.18,-175), new Point3D(-4.3,-.18,-175));
        root.Children.Add(Model(road, Color.FromRgb(36,43,47)));

        var roadEdge = new MeshGeometry3D();
        AddQuad(roadEdge, new Point3D(-4.55,-.16,45), new Point3D(-4.3,-.16,45), new Point3D(-4.3,-.16,-175), new Point3D(-4.55,-.16,-175));
        AddQuad(roadEdge, new Point3D(4.3,-.16,45), new Point3D(4.55,-.16,45), new Point3D(4.55,-.16,-175), new Point3D(4.3,-.16,-175));
        root.Children.Add(Model(roadEdge, Color.FromRgb(115,130,121)));

        for (double z = 34; z > -170; z -= 13)
        {
            var line = new MeshGeometry3D();
            AddQuad(line, new Point3D(-.09,-.145,z), new Point3D(.09,-.145,z), new Point3D(.09,-.145,z-5), new Point3D(-.09,-.145,z-5));
            root.Children.Add(Model(line, Color.FromRgb(194,185,146), emissive: true));
        }

        for (int i = 0; i < 13; i++)
        {
            double z = -32 - i * 10.5;
            AddMountain(root, -28 - _random.NextDouble()*8, z - 22, 16 + _random.NextDouble()*8, 24 + _random.NextDouble()*14, mountain);
            AddMountain(root, 28 + _random.NextDouble()*8, z - 28, 17 + _random.NextDouble()*8, 25 + _random.NextDouble()*15, mountain);
        }

        for (int i = 0; i < 27; i++)
        {
            double z = 17 - i * 6.1;
            double offset = 8.5 + _random.NextDouble()*7.5;
            AddPine(root, -offset, z, 5.2 + _random.NextDouble()*4.6, foliage);
            AddPine(root, offset + _random.NextDouble()*3, z - 2, 5.0 + _random.NextDouble()*5.2, foliage);
            if (i % 2 == 0)
            {
                AddPine(root, -offset - 6, z - 4, 7.5 + _random.NextDouble()*4, Color.FromRgb(8,38,33));
                AddPine(root, offset + 6, z - 5, 7.2 + _random.NextDouble()*4, Color.FromRgb(8,38,33));
            }
        }

        var moon = new MeshGeometry3D();
        AddSphere(moon, new Point3D(-17,18,-100), 3.2, 18, 12);
        root.Children.Add(Model(moon, Color.FromRgb(216,228,231), emissive: true));

        if (sceneName != "Moonlit Ridge")
        {
            for (int i = 0; i < 5; i++)
            {
                var ribbon = new MeshGeometry3D();
                double x = -24 + i * 9;
                AddQuad(ribbon, new Point3D(x,18,-118), new Point3D(x+7,20,-118), new Point3D(x+14,17,-118), new Point3D(x+7,15,-118));
                root.Children.Add(Model(ribbon, Color.FromArgb(95,65,220,174), emissive: true));
            }
        }

        for (int i = 0; i < 180; i++)
        {
            var star = new MeshGeometry3D();
            double x = (_random.NextDouble()-.5)*95;
            double y = 9 + _random.NextDouble()*27;
            double z = -55 - _random.NextDouble()*100;
            AddSphere(star, new Point3D(x,y,z), .10 + _random.NextDouble()*.10, 5, 4);
            root.Children.Add(Model(star, Color.FromRgb(190,218,237), emissive: true));
        }
        return root;
    }

    private void AddPine(Model3DGroup root, double x, double z, double height, Color color)
    {
        var tree = new Model3DGroup();
        var trunk = new MeshGeometry3D();
        AddCylinder(trunk, new Point3D(x,0,z), .22, height*.28, 7);
        tree.Children.Add(Model(trunk, Color.FromRgb(72,51,38)));
        for (int tier = 0; tier < 3; tier++)
        {
            var crown = new MeshGeometry3D();
            double baseY = height * (.22 + tier*.22);
            double tierHeight = height * .48;
            double radius = height * (.34 - tier*.065);
            AddCone(crown, new Point3D(x,baseY,z), radius, tierHeight, 9);
            Color tint = Color.FromRgb(
                (byte)Math.Clamp(color.R + tier*2,0,255),
                (byte)Math.Clamp(color.G + tier*5,0,255),
                (byte)Math.Clamp(color.B + tier*3,0,255));
            tree.Children.Add(Model(crown,tint));
        }

        var sway = new AxisAngleRotation3D(new Vector3D(0,0,1),0);
        tree.Transform = new RotateTransform3D(sway,new Point3D(x,0,z));
        root.Children.Add(tree);
        _trees.Add(new TreeSway(sway,_random.NextDouble()*Math.PI*2,.8+_random.NextDouble()*1.8));
    }

    private static void AddMountain(Model3DGroup root, double x, double z, double width, double height, Color color)
    {
        var mesh = new MeshGeometry3D();
        Point3D a = new(x-width,0,z), b = new(x, height,z-5), c = new(x+width,0,z);
        Point3D d = new(x,0,z+width*.65);
        AddTriangle(mesh,a,b,d); AddTriangle(mesh,b,c,d); AddTriangle(mesh,c,a,d);
        root.Children.Add(Model(mesh,color));
    }

    private static void AddCone(MeshGeometry3D mesh, Point3D center, double radius, double height, int segments)
    {
        Point3D apex = new(center.X,center.Y+height,center.Z);
        for(int i=0;i<segments;i++)
        {
            double a1=2*Math.PI*i/segments, a2=2*Math.PI*(i+1)/segments;
            Point3D p1=new(center.X+Math.Cos(a1)*radius,center.Y,center.Z+Math.Sin(a1)*radius);
            Point3D p2=new(center.X+Math.Cos(a2)*radius,center.Y,center.Z+Math.Sin(a2)*radius);
            AddTriangle(mesh,p1,p2,apex);
        }
    }

    private static void AddCylinder(MeshGeometry3D mesh, Point3D center, double radius, double height, int segments)
    {
        for(int i=0;i<segments;i++)
        {
            double a1=2*Math.PI*i/segments, a2=2*Math.PI*(i+1)/segments;
            Point3D p1=new(center.X+Math.Cos(a1)*radius,center.Y,center.Z+Math.Sin(a1)*radius);
            Point3D p2=new(center.X+Math.Cos(a2)*radius,center.Y,center.Z+Math.Sin(a2)*radius);
            Point3D p3=new(p2.X,center.Y+height,p2.Z), p4=new(p1.X,center.Y+height,p1.Z);
            AddTriangle(mesh,p1,p2,p3); AddTriangle(mesh,p1,p3,p4);
        }
    }

    private static void AddSphere(MeshGeometry3D mesh, Point3D center, double radius, int slices, int stacks)
    {
        for(int y=0;y<stacks;y++)
        {
            double p1=Math.PI*y/stacks, p2=Math.PI*(y+1)/stacks;
            for(int x=0;x<slices;x++)
            {
                double t1=2*Math.PI*x/slices, t2=2*Math.PI*(x+1)/slices;
                Point3D a=SpherePoint(center,radius,p1,t1), b=SpherePoint(center,radius,p1,t2);
                Point3D c=SpherePoint(center,radius,p2,t2), d=SpherePoint(center,radius,p2,t1);
                AddTriangle(mesh,a,b,c); AddTriangle(mesh,a,c,d);
            }
        }
    }

    private static Point3D SpherePoint(Point3D c,double r,double p,double t)
        => new(c.X+r*Math.Sin(p)*Math.Cos(t),c.Y+r*Math.Cos(p),c.Z+r*Math.Sin(p)*Math.Sin(t));

    private static void AddQuad(MeshGeometry3D mesh, Point3D a, Point3D b, Point3D c, Point3D d)
    {
        AddTriangle(mesh,a,b,c); AddTriangle(mesh,a,c,d);
    }

    private static void AddTriangle(MeshGeometry3D mesh, Point3D a, Point3D b, Point3D c)
    {
        Vector3D normal = Vector3D.CrossProduct(b-a,c-a);
        if (normal.Length > 0) normal.Normalize();
        int i = mesh.Positions.Count;
        mesh.Positions.Add(a); mesh.Positions.Add(b); mesh.Positions.Add(c);
        mesh.Normals.Add(normal); mesh.Normals.Add(normal); mesh.Normals.Add(normal);
        mesh.TextureCoordinates.Add(new Point(0,1)); mesh.TextureCoordinates.Add(new Point(.5,0)); mesh.TextureCoordinates.Add(new Point(1,1));
        mesh.TriangleIndices.Add(i); mesh.TriangleIndices.Add(i+1); mesh.TriangleIndices.Add(i+2);
    }

    private static GeometryModel3D Model(MeshGeometry3D mesh, Color color, bool emissive = false)
    {
        var brush = new SolidColorBrush(color);
        brush.Freeze();
        Material material = emissive ? new EmissiveMaterial(brush) : new DiffuseMaterial(brush);
        return new GeometryModel3D(mesh,material) { BackMaterial = material };
    }

    private void Animate()
    {
        if (DesktopLayerHost.IsFullscreenForeground()) return;
        _time += .012;
        double travel = (_time * .38) % 46;
        _camera.Position = new Point3D(Math.Sin(_time*.12)*.55,4.7+Math.Sin(_time*.31)*.22,23-travel);
        _camera.LookDirection = new Vector3D(-Math.Sin(_time*.12)*.3,-.13,-1);
        foreach (var tree in _trees)
            tree.Rotation.Angle = Math.Sin(_time*.8+tree.Phase)*tree.Amount;
    }
}
