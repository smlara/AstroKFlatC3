using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Net;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

namespace ASCOM.AstroK
{
    /// <summary>
    /// Una imagen de firmware lista para grabar, venga de un fichero o de
    /// internet. El nombre es astrokpanel_&lt;variante&gt;_v&lt;x.y.z&gt;_&lt;aaaammdd&gt;.bin,
    /// el que pone scripts/build_fw.ps1 y el que filtra bin/fw.php: de él salen
    /// la variante (hoy solo EL) y la versión, así que no se acepta otro.
    /// </summary>
    public sealed class ImagenFirmware
    {
        public static readonly Regex PatronNombre =
            new Regex(@"^astrokpanel_([A-Za-z0-9]+)_v(\d+\.\d+\.\d+)_(\d{4})(\d{2})(\d{2})\.bin$", RegexOptions.CultureInvariant);

        // Particiones app0/app1 de la tabla por defecto del C3 (1280 KB).
        public const int TamanoMaximo = 0x140000;

        public string Nombre { get; private set; }
        public string Variante { get; private set; }
        public Version Version { get; private set; }
        public DateTime Fecha { get; private set; }
        public int ChipId { get; private set; }
        /// <summary>La imagen del programa, lo que va a la partición OTA.</summary>
        public byte[] Datos { get; private set; }
        /// <summary>La imagen LittleFS de la web (firmware 2.0), o null si el .bin no la lleva.</summary>
        public byte[] Web { get; private set; }

        // Desde 2.0 scripts/build_fw.ps1 pone la web detrás del programa y
        // cierra con 12 bytes: tamaño del programa y de la web (uint32 little
        // endian) y la marca "AKPK". Un .bin sin la marca es solo el programa.
        private static readonly byte[] MarcaPaquete = { (byte)'A', (byte)'K', (byte)'P', (byte)'K' };
        private const int TamanoCola = 12;

        // Partición spiffs de la tabla por defecto del C3 (1408 KB).
        public const int TamanoMaximoWeb = 0x160000;

        /// <summary>null si no vale; en claveError, la clave de Textos con el motivo.</summary>
        public static ImagenFirmware Crear(string nombre, byte[] datos, out string claveError)
        {
            claveError = null;
            byte[] web = null;
            if (datos != null && datos.Length > TamanoCola && TerminaEnMarca(datos))
            {
                int fin = datos.Length - TamanoCola;
                long tamApp = BitConverter.ToUInt32(datos, fin);
                long tamWeb = BitConverter.ToUInt32(datos, fin + 4);
                if (tamApp + tamWeb != fin || tamWeb == 0 || tamWeb > TamanoMaximoWeb)
                { claveError = "fw.errNoEsImagen"; return null; }
                web = new byte[tamWeb];
                Buffer.BlockCopy(datos, (int)tamApp, web, 0, (int)tamWeb);
                var app = new byte[tamApp];
                Buffer.BlockCopy(datos, 0, app, 0, (int)tamApp);
                datos = app;
            }

            Match m = PatronNombre.Match(nombre ?? "");
            DateTime fecha;
            if (!m.Success || !DateTime.TryParseExact(m.Groups[3].Value + m.Groups[4].Value + m.Groups[5].Value, "yyyyMMdd",
                                                      CultureInfo.InvariantCulture, DateTimeStyles.None, out fecha))
            { claveError = "fw.errNombre"; return null; }

            // Cabecera de imagen ESP32: 0xE9 y el chip en los bytes 12-13.
            if (datos == null || datos.Length < 24 || datos[0] != 0xE9) { claveError = "fw.errNoEsImagen"; return null; }
            if (datos.Length > TamanoMaximo) { claveError = "fw.errGrande"; return null; }

            return new ImagenFirmware
            {
                Nombre = nombre,
                Variante = m.Groups[1].Value,
                Version = Version.Parse(m.Groups[2].Value),
                Fecha = fecha,
                ChipId = datos[12] | (datos[13] << 8),
                Datos = datos,
                Web = web
            };
        }

        private static bool TerminaEnMarca(byte[] datos)
        {
            for (int i = 0; i < MarcaPaquete.Length; i++)
                if (datos[datos.Length - MarcaPaquete.Length + i] != MarcaPaquete[i]) return false;
            return true;
        }
    }

    /// <summary>Un firmware del catálogo de internet.</summary>
    public sealed class FirmwareRemoto
    {
        public string Fichero;
        public string Url;
        public string Variante;
        public Version Version;
        public string Fecha;
        public long Tamano;
        public string Sha256;
        private Dictionary<string, object> _descripcion;

        public string Descripcion(string idioma)
        {
            if (_descripcion == null) return "";
            object t;
            if (_descripcion.TryGetValue(idioma, out t) && t != null) return Convert.ToString(t);
            if (_descripcion.TryGetValue("en", out t) && t != null) return Convert.ToString(t);
            return "";
        }

        internal static FirmwareRemoto Desde(Dictionary<string, object> d)
        {
            Version v;
            string fichero = Catalogo.Texto(d, "file");
            if (!ImagenFirmware.PatronNombre.IsMatch(fichero) || !Version.TryParse(Catalogo.Texto(d, "version"), out v))
                return null;

            long tamano;
            long.TryParse(Catalogo.Texto(d, "size"), NumberStyles.Integer, CultureInfo.InvariantCulture, out tamano);
            object desc;
            d.TryGetValue("description", out desc);
            return new FirmwareRemoto
            {
                Fichero = fichero,
                Url = Catalogo.Texto(d, "url"),
                Variante = Catalogo.Texto(d, "variant"),
                Version = v,
                Fecha = Catalogo.Texto(d, "date"),
                Tamano = tamano,
                Sha256 = Catalogo.Texto(d, "sha256").ToLowerInvariant(),
                _descripcion = desc as Dictionary<string, object>
            };
        }
    }

    /// <summary>Un instalador de la app publicado junto a los firmwares.</summary>
    public sealed class AppRemota
    {
        public string Url;
        public Version Version;
    }

    /// <summary>
    /// Catálogo de astrok.eu: bin/fw.php lista en JSON los firmwares y los
    /// instaladores de su carpeta. Aquí se lee y se descarga lo elegido,
    /// comprobando tamaño y SHA-256 contra la lista.
    /// </summary>
    public static class Catalogo
    {
        public const string Url = "https://astrok.eu/flat/fw.php";
        private const int TimeoutMs = 15000;

        public static List<FirmwareRemoto> Consultar(out AppRemota appMasNueva)
        {
            string json;
            using (var web = new ClienteWeb())
            {
                web.Headers[HttpRequestHeader.CacheControl] = "no-cache";
                json = web.DownloadString(Url);
            }

            var raiz = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(json);
            var lista = new List<FirmwareRemoto>();
            foreach (Dictionary<string, object> d in Entradas(raiz, "firmwares"))
            {
                FirmwareRemoto f = FirmwareRemoto.Desde(d);
                if (f != null) lista.Add(f);
            }

            appMasNueva = null;
            foreach (Dictionary<string, object> d in Entradas(raiz, "apps"))
            {
                Version v;
                string url = Texto(d, "url");
                // Se abre en el navegador: solo https.
                if (!Version.TryParse(Texto(d, "version"), out v) ||
                    !url.StartsWith("https://", StringComparison.OrdinalIgnoreCase)) continue;
                if (appMasNueva == null || v > appMasNueva.Version) appMasNueva = new AppRemota { Url = url, Version = v };
            }
            return lista;
        }

        /// <summary>La más nueva para esta variante, si es más nueva que la del equipo.</summary>
        public static FirmwareRemoto MasNuevaPara(List<FirmwareRemoto> lista, string variante, Version actual)
        {
            FirmwareRemoto mejor = null;
            foreach (FirmwareRemoto f in lista)
            {
                if (!string.Equals(f.Variante, variante, StringComparison.OrdinalIgnoreCase)) continue;
                if (mejor == null || f.Version > mejor.Version) mejor = f;
            }
            return mejor != null && (actual == null || mejor.Version > actual) ? mejor : null;
        }

        /// <summary>Lanza InvalidDataException si no cuadra con la lista.</summary>
        public static byte[] Descargar(FirmwareRemoto f)
        {
            byte[] datos;
            using (var web = new ClienteWeb()) datos = web.DownloadData(f.Url);

            if (f.Tamano > 0 && datos.Length != f.Tamano)
                throw new InvalidDataException(string.Format("{0} bytes, expected {1}", datos.Length, f.Tamano));
            if (!string.IsNullOrEmpty(f.Sha256))
            {
                string sha;
                using (var h = SHA256.Create()) sha = Hex(h.ComputeHash(datos));
                if (sha != f.Sha256) throw new InvalidDataException("SHA-256 mismatch");
            }
            return datos;
        }

        public static string Hex(byte[] bytes)
        {
            var sb = new System.Text.StringBuilder(bytes.Length * 2);
            foreach (byte b in bytes) sb.Append(b.ToString("x2"));
            return sb.ToString();
        }

        internal static string Texto(Dictionary<string, object> d, string clave)
        {
            object v;
            return d.TryGetValue(clave, out v) && v != null ? Convert.ToString(v, CultureInfo.InvariantCulture) : "";
        }

        private static IEnumerable<Dictionary<string, object>> Entradas(Dictionary<string, object> raiz, string clave)
        {
            object lista;
            if (raiz == null || !raiz.TryGetValue(clave, out lista) || !(lista is ArrayList)) yield break;
            foreach (object e in (ArrayList)lista)
            {
                var d = e as Dictionary<string, object>;
                if (d != null) yield return d;
            }
        }

        /// <summary>WebClient con timeout.</summary>
        private sealed class ClienteWeb : WebClient
        {
            protected override WebRequest GetWebRequest(Uri address)
            {
                WebRequest r = base.GetWebRequest(address);
                if (r != null) r.Timeout = TimeoutMs;
                return r;
            }
        }
    }
}
