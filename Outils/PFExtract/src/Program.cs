// PFExtract — lit les fichiers du jeu Satisfactory (pak / utoc / ucas) en lecture seule et extrait :
//   lister <filtre>                          : chemins des assets qui contiennent le filtre
//   json <chemin> [sortie.json]              : toutes les exports d'un asset en JSON (Blueprints : composants, positions)
//   maillages <filtre> <dossier> [max]       : maillages statiques (LOD0) en OBJ + MTL + resume.json
// Options globales (avant la commande) : --paks <dossier Paks> --usmap <fichier> --oodle <liboo2core...so>
using System.Globalization;
using System.Text;
using CUE4Parse.Compression;
using CUE4Parse.FileProvider;
using CUE4Parse.MappingsProvider.Usmap;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Versions;
using Newtonsoft.Json;
using OodleDotNet;

var argList = args.ToList();
string Opt(string name, string def)
{
    var i = argList.IndexOf(name);
    if (i < 0 || i + 1 >= argList.Count) return def;
    var v = argList[i + 1];
    argList.RemoveRange(i, 2);
    return v;
}
var paks = Opt("--paks", "");
var usmap = Opt("--usmap", "");
var oodle = Opt("--oodle", "");
var game = Opt("--version", "GAME_UE5_3");
var withUv = argList.Remove("--uv");
if (argList.Count == 0 || paks == "")
{
    Console.WriteLine("Usage : PFExtract --paks <dossier> --usmap <fichier> --oodle <so> lister|json|maillages ...");
    return 1;
}
CultureInfo.DefaultThreadCurrentCulture = CultureInfo.InvariantCulture;
Thread.CurrentThread.CurrentCulture = CultureInfo.InvariantCulture;

if (oodle != "") OodleHelper.Initialize(new Oodle(oodle));
var provider = new DefaultFileProvider(paks, SearchOption.TopDirectoryOnly, true,
    new VersionContainer(Enum.Parse<EGame>(game)));
if (usmap != "") provider.MappingsContainer = new FileUsmapTypeMappingsProvider(usmap);
provider.Initialize();
var mounted = provider.Mount();
Console.Error.WriteLine($"[PFExtract] {mounted} archive(s) montée(s), {provider.Files.Count} fichier(s)");

var cmd = argList[0].ToLowerInvariant();
switch (cmd)
{
    case "lister":
    {
        var filter = argList.Count > 1 ? argList[1] : "";
        foreach (var path in provider.Files.Keys.Where(k => k.EndsWith(".uasset") && k.Contains(filter, StringComparison.OrdinalIgnoreCase)).OrderBy(k => k))
            Console.WriteLine(path);
        return 0;
    }
    case "json":
    {
        var path = argList[1];
        var exports = provider.LoadPackage(path).GetExports();
        var json = JsonConvert.SerializeObject(exports, Formatting.Indented);
        if (argList.Count > 2) File.WriteAllText(argList[2], json); else Console.WriteLine(json);
        return 0;
    }
    case "texture":
    {
        // texture <chemin> <sortie> : première mip brute + fichier .txt (format, largeur, hauteur)
        var tex = provider.LoadPackage(argList[1]).GetExports().OfType<CUE4Parse.UE4.Assets.Exports.Texture.UTexture>().First();
        var mip = tex.GetFirstMip()!;
        File.WriteAllBytes(argList[2], mip.BulkData!.Data!);
        File.WriteAllText(argList[2] + ".txt", $"{tex.Format} {mip.SizeX} {mip.SizeY} {mip.SizeZ}");
        Console.WriteLine($"{tex.Format} {mip.SizeX}x{mip.SizeY}x{mip.SizeZ} {mip.BulkData.Data!.Length} octets");
        return 0;
    }
    case "maillages":
    {
        var filter = argList[1];
        var outDir = argList[2];
        var max = argList.Count > 3 ? int.Parse(argList[3]) : 200;
        Directory.CreateDirectory(outDir);
        var summary = new List<object>();
        var done = 0;
        foreach (var path in provider.Files.Keys.Where(k => k.EndsWith(".uasset") && k.Contains(filter, StringComparison.OrdinalIgnoreCase)).OrderBy(k => k))
        {
            if (done >= max) break;
            IEnumerable<UObject> exports;
            try { exports = provider.LoadPackage(path).GetExports(); }
            catch (Exception e) { Console.Error.WriteLine($"[ERREUR] {path} : {e.Message}"); continue; }
            foreach (var mesh in exports.OfType<UStaticMesh>())
            {
                try
                {
                    var info = WriteObj(mesh, path, outDir, withUv);
                    if (info != null) { summary.Add(info); done++; Console.WriteLine($"OK {path}"); }
                }
                catch (Exception e) { Console.Error.WriteLine($"[ERREUR] {path} : {e.Message}"); }
            }
        }
        File.WriteAllText(Path.Combine(outDir, "resume.json"), JsonConvert.SerializeObject(summary, Formatting.Indented));
        Console.Error.WriteLine($"[PFExtract] {done} maillage(s) écrit(s) dans {outDir}");
        return 0;
    }
}
Console.WriteLine($"Commande inconnue : {cmd}");
return 1;

static object? WriteObj(UStaticMesh mesh, string path, string outDir, bool withUv)
{
    var lod = mesh.RenderData?.LODs?.FirstOrDefault(l => !l.SkipLod);
    if (lod == null) return null;
    var pos = lod.PositionVertexBuffer!.Verts;
    var uv = lod.VertexBuffer!.UV;
    var idx = lod.IndexBuffer!;
    var name = mesh.Name;
    var slots = mesh.StaticMaterials.Select((m, i) => new
    {
        Index = i,
        Slot = m.MaterialSlotName?.Text ?? $"Slot{i}",
        Material = m.MaterialInterface?.ResolvedObject?.GetPathName() ?? ""
    }).ToList();

    var sb = new StringBuilder();
    sb.AppendLine($"# {path}");
    sb.AppendLine($"mtllib {name}.mtl");
    foreach (var v in pos) sb.AppendLine($"v {v.X:0.###} {v.Y:0.###} {v.Z:0.###}");
    foreach (var item in uv)
    {
        var t = item.UV.Length > 0 ? item.UV[0] : default;
        sb.AppendLine($"vt {t.U:0.#####} {1 - t.V:0.#####}");
    }
    foreach (var item in uv)
    {
        var n = item.Normal.Length > 2 ? item.Normal[2] : default;
        sb.AppendLine($"vn {n.X:0.###} {n.Y:0.###} {n.Z:0.###}");
    }
    var tris = 0;
    foreach (var s in lod.Sections)
    {
        var slot = s.MaterialIndex >= 0 && s.MaterialIndex < slots.Count ? slots[s.MaterialIndex].Slot : $"Slot{s.MaterialIndex}";
        sb.AppendLine($"g {name}_{slot}");
        sb.AppendLine($"usemtl {slot}");
        for (var t = 0; t < s.NumTriangles; t++)
        {
            var a = idx[s.FirstIndex + t * 3] + 1;
            var b = idx[s.FirstIndex + t * 3 + 1] + 1;
            var c = idx[s.FirstIndex + t * 3 + 2] + 1;
            sb.AppendLine($"f {a}/{a}/{a} {b}/{b}/{b} {c}/{c}/{c}");
        }
        tris += s.NumTriangles;
    }
    File.WriteAllText(Path.Combine(outDir, name + ".obj"), sb.ToString());
    if (withUv)
    {
        // Tous les jeux d'UV + section (matériau) de chaque sommet, pour étudier le codage de la peinture.
        var section = new int[pos.Length];
        foreach (var s in lod.Sections)
            for (var t = 0; t < s.NumTriangles * 3; t++) section[idx[s.FirstIndex + t]] = s.MaterialIndex;
        var csv = new StringBuilder("i,x,y,z,mat");
        var nuv = uv.Length > 0 ? uv[0].UV.Length : 0;
        for (var c = 0; c < nuv; c++) csv.Append($",u{c},v{c}");
        csv.AppendLine();
        for (var i = 0; i < pos.Length; i++)
        {
            csv.Append($"{i},{pos[i].X:0.#},{pos[i].Y:0.#},{pos[i].Z:0.#},{section[i]}");
            foreach (var t in uv[i].UV) csv.Append($",{t.U:0.#####},{t.V:0.#####}");
            csv.AppendLine();
        }
        File.WriteAllText(Path.Combine(outDir, name + "_uv.csv"), csv.ToString());
    }
    var mtl = new StringBuilder();
    foreach (var s in slots) mtl.AppendLine($"newmtl {s.Slot}\nKd 0.6 0.6 0.6\n");
    File.WriteAllText(Path.Combine(outDir, name + ".mtl"), mtl.ToString());

    float minX = float.MaxValue, minY = float.MaxValue, minZ = float.MaxValue, maxX = float.MinValue, maxY = float.MinValue, maxZ = float.MinValue;
    foreach (var v in pos)
    {
        minX = Math.Min(minX, v.X); minY = Math.Min(minY, v.Y); minZ = Math.Min(minZ, v.Z);
        maxX = Math.Max(maxX, v.X); maxY = Math.Max(maxY, v.Y); maxZ = Math.Max(maxZ, v.Z);
    }
    return new
    {
        Asset = path, Mesh = name, Vertices = pos.Length, Triangles = tris, LODs = mesh.RenderData!.LODs!.Length,
        Min = new[] { minX, minY, minZ }, Max = new[] { maxX, maxY, maxZ }, Materials = slots
    };
}
