// Transforma as imagens de vinis_customizados/ em vinis do jogo: data/vinyls_custom.json e data/assets/vinyls_custom.png.
// Corre no Windows sem instalar nada: tools/vinis_customizados.ps1 compila-o. Mesmo formato de tools/build_vinyls.py.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

public static class VinisCustomizados
{
    const int Cell = 160, Columns = 12, Margin = 9, Spread = 7, S = 4;
    const int N = Cell * S, Max = 96;

    public static int Run(string root)
    {
        string source = Path.Combine(root, "vinis_customizados");
        string json = Path.Combine(root, "data", "vinyls_custom.json");
        string png = Path.Combine(root, "data", "assets", "vinyls_custom.png");
        List<string> files = new List<string>();
        if (Directory.Exists(source))
            foreach (string f in Directory.GetFiles(source))
                if (f.ToLowerInvariant().EndsWith(".png")) files.Add(f);
        files.Sort(StringComparer.OrdinalIgnoreCase);

        List<byte[]> cells = new List<byte[]>();
        List<string> lines = new List<string>();
        foreach (string f in files)
        {
            string file = Path.GetFileName(f);
            if (cells.Count == Max) { Console.WriteLine("AVISO: so cabem " + Max + " vinis, fica de fora: " + file); continue; }
            try
            {
                double aspect;
                byte[] cell = Convert(f, out aspect);
                if (cell == null) { Console.WriteLine("AVISO: nao encontrei nenhuma forma em " + file); continue; }
                double w = aspect >= 1 ? Math.Min(2.4, 0.55 * aspect) : 0.55 * aspect;
                string name = Path.GetFileNameWithoutExtension(f).Replace('_', ' ').Trim();
                lines.Add(string.Format(CultureInfo.InvariantCulture, "  {{\"id\": \"{0}\", \"name\": \"{1}\", \"category\": \"custom\", \"cell\": {2}, \"width_m\": {3:0.000}, \"height_m\": {4:0.000}}}",
                    Id(name), Escape(name), cells.Count, w, w / aspect));
                cells.Add(cell);
            }
            catch (Exception e) { Console.WriteLine("AVISO: nao consegui ler " + file + ": " + e.Message); }
        }
        if (cells.Count == 0)
        {
            File.Delete(json);
            File.Delete(png);
            Console.WriteLine("Vinis customizados: nenhum");
            return 0;
        }

        int rows = (cells.Count + Columns - 1) / Columns;
        byte[] atlas = new byte[rows * Cell * Columns * Cell];
        for (int i = 0; i < cells.Count; i++)
            for (int y = 0; y < Cell; y++)
                Array.Copy(cells[i], y * Cell, atlas, ((i / Columns) * Cell + y) * Columns * Cell + (i % Columns) * Cell, Cell);
        Save(atlas, Columns * Cell, rows * Cell, png);
        File.WriteAllText(json, "{\n \"rows\": " + rows + ",\n \"shapes\": [\n" + string.Join(",\n", lines.ToArray()) + "\n ]\n}\n", new UTF8Encoding(false));
        Console.WriteLine("Vinis customizados: " + cells.Count);
        return 0;
    }

    // O mesmo nome da sempre o mesmo id: os carros guardados nao perdem o vinil quando se juntam outros
    static string Id(string name)
    {
        uint hash = 2166136261;
        StringBuilder text = new StringBuilder("custom_");
        foreach (char c in name.ToLowerInvariant())
        {
            hash = unchecked((hash ^ c) * 16777619);
            text.Append((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : '_');
        }
        return text.Append('_').Append(hash.ToString("x8")).ToString();
    }

    static string Escape(string s)
    {
        return s.Replace("\\", "\\\\").Replace("\"", "\\\"");
    }

    static byte[] Convert(string file, out double aspect)
    {
        aspect = 1;
        int w, h;
        byte[] px;  // B, G, R, A
        using (Bitmap raw = new Bitmap(file))
        {
            w = raw.Width;
            h = raw.Height;
            using (Bitmap bmp = raw.Clone(new Rectangle(0, 0, w, h), PixelFormat.Format32bppArgb))
            {
                BitmapData d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
                px = new byte[w * h * 4];
                for (int y = 0; y < h; y++) Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), px, y * w * 4, w * 4);
                bmp.UnlockBits(d);
            }
        }

        // Com transparencia manda ela; sem transparencia, e forma tudo o que for diferente da cor do canto
        long clear = 0;
        for (int i = 3; i < px.Length; i += 4) if (px[i] < 128) clear++;
        bool alpha = clear * 200 > (long)w * h;
        float[] ink = new float[w * h];
        for (int i = 0; i < ink.Length; i++)
        {
            if (alpha) { ink[i] = px[i * 4 + 3] / 255f; continue; }
            int b = px[i * 4] - px[0], g = px[i * 4 + 1] - px[1], r = px[i * 4 + 2] - px[2];
            ink[i] = (float)Math.Min(1.0, Math.Sqrt(b * b + g * g + r * r) / 220.0);
        }
        int x0 = w, y0 = h, x1 = -1, y1 = -1;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (ink[y * w + x] >= 0.5f) { x0 = Math.Min(x0, x); x1 = Math.Max(x1, x); y0 = Math.Min(y0, y); y1 = Math.Max(y1, y); }
        if (x1 < x0 + 2 || y1 < y0 + 2) return null;
        double bw = x1 - x0 + 1, bh = y1 - y0 + 1;
        aspect = bw / bh;

        // A forma enche a celula; cada ponto e a media da area da imagem que lhe toca
        double[] sum = new double[(w + 1) * (h + 1)];
        for (int y = 0; y < h; y++)
        {
            double line = 0;
            for (int x = 0; x < w; x++) { line += ink[y * w + x]; sum[(y + 1) * (w + 1) + x + 1] = sum[y * (w + 1) + x + 1] + line; }
        }
        int inner = (Cell - 2 * Margin) * S, pad = Margin * S;
        bool[] shape = new bool[N * N];
        double sx = bw / inner, sy = bh / inner;
        for (int y = 0; y < inner; y++)
            for (int x = 0; x < inner; x++)
            {
                double cx = x0 + (x + 0.5) * sx, cy = y0 + (y + 0.5) * sy, rx = Math.Max(sx, 1) * 0.5, ry = Math.Max(sy, 1) * 0.5;
                double ax = Math.Max(0, cx - rx), bx = Math.Min(w, cx + rx), ay = Math.Max(0, cy - ry), by = Math.Min(h, cy + ry);
                double area = At(sum, w, h, bx, by) - At(sum, w, h, ax, by) - At(sum, w, h, bx, ay) + At(sum, w, h, ax, ay);
                shape[(y + pad) * N + x + pad] = area >= 0.5 * (bx - ax) * (by - ay);
            }

        double[] inside = Distance(shape, false), outside = Distance(shape, true);
        byte[] cell = new byte[Cell * Cell];
        for (int y = 0; y < Cell; y++)
            for (int x = 0; x < Cell; x++)
            {
                double d = 0;
                for (int k = 0; k < S * S; k++) { int at = (y * S + k / S) * N + x * S + k % S; d += inside[at] - outside[at]; }
                d /= S * S * S;
                cell[y * Cell + x] = (byte)Math.Round(Math.Max(0, Math.Min(255, 127.5 + d / Spread * 127.5)));
            }
        return cell;
    }

    // Soma acumulada lida entre pixeis
    static double At(double[] sum, int w, int h, double x, double y)
    {
        int ix = Math.Min(w - 1, (int)x), iy = Math.Min(h - 1, (int)y), line = w + 1;
        double fx = x - ix, fy = y - iy;
        double top = sum[iy * line + ix] * (1 - fx) + sum[iy * line + ix + 1] * fx;
        double low = sum[(iy + 1) * line + ix] * (1 - fx) + sum[(iy + 1) * line + ix + 1] * fx;
        return top * (1 - fy) + low * fy;
    }

    // Distancia de cada ponto ao mais proximo que tem o valor pedido (Felzenszwalb)
    static double[] Distance(bool[] shape, bool target)
    {
        double[] f = new double[N * N];
        for (int i = 0; i < f.Length; i++) f[i] = shape[i] == target ? 0 : 1e12;
        double[] line = new double[N], z = new double[N + 1];
        int[] v = new int[N];
        for (int pass = 0; pass < 2; pass++)
            for (int k = 0; k < N; k++)
            {
                int start = pass == 0 ? k : k * N, step = pass == 0 ? N : 1;
                for (int q = 0; q < N; q++) line[q] = f[start + q * step];
                int top = 0;
                v[0] = 0; z[0] = double.NegativeInfinity; z[1] = double.PositiveInfinity;
                for (int q = 1; q < N; q++)
                {
                    double s = Meet(line, v[top], q);
                    while (s <= z[top]) { top--; s = Meet(line, v[top], q); }
                    top++;
                    v[top] = q; z[top] = s; z[top + 1] = double.PositiveInfinity;
                }
                top = 0;
                for (int q = 0; q < N; q++)
                {
                    while (z[top + 1] < q) top++;
                    double d = q - v[top];
                    f[start + q * step] = d * d + line[v[top]];
                }
            }
        for (int i = 0; i < f.Length; i++) f[i] = Math.Sqrt(f[i]);
        return f;
    }

    static double Meet(double[] line, int a, int b)
    {
        return ((line[b] + (double)b * b) - (line[a] + (double)a * a)) / (2.0 * (b - a));
    }

    static void Save(byte[] gray, int w, int h, string file)
    {
        byte[] px = new byte[w * h * 4];
        for (int i = 0; i < gray.Length; i++) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = gray[i]; px[i * 4 + 3] = 255; }
        using (Bitmap bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            BitmapData d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            for (int y = 0; y < h; y++) Marshal.Copy(px, y * w * 4, new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), w * 4);
            bmp.UnlockBits(d);
            bmp.Save(file, ImageFormat.Png);
        }
    }
}
