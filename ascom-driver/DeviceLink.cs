using System;
using System.Globalization;
using System.IO.Ports;
using System.Text;
using System.Threading;

namespace ASCOM.AstroK
{
    /// <summary>Lo que contesta el equipo a >S.</summary>
    public sealed class EstadoPanel
    {
        public bool Moviendo;
        public bool Luz;
        public int Tapa;   // 0 desconocida, 1 cerrada, 2 abierta, 3 error
    }

    /// <summary>Pulsos del servo en us; 0 = sin definir.</summary>
    public sealed class Calibracion
    {
        public int Pulso;
        public int Cerrada;
        public int Abierta;
    }

    /// <summary>
    /// Protocolo Alnitak (>X -> *Xiiddd, una línea por orden) por el USB del
    /// ESP32-C3 o por Bluetooth (BleCanal), más las extensiones propias: >H,
    /// >U y >Q (tapa), >I y >W (actualización) y, desde el firmware 2.0, >N
    /// (red y configuración) y >A (PIN de Bluetooth).
    ///
    /// No depende de ASCOM a propósito: así la herramienta independiente
    /// funciona en un equipo sin ASCOM Platform instalado.
    /// </summary>
    public class DeviceLink : IDisposable
    {
        public const int BrilloMaximo = 255;

        // Los mismos limites que el firmware (SERVO_MIN_US y SERVO_MAX_US).
        public const int PulsoMinimo = 500;
        public const int PulsoMaximo = 2500;

        private const string IdSinTapa = "19";
        private const string IdConTapa = "99";

        private const int TimeoutMs = 1500;
        // Abrir el puerto reinicia el C3, y hasta que acaba la bienvenida del
        // OLED (unos 2 s) no atiende órdenes.
        private const int EsperaArranqueMs = 8000;

        /// <summary>Lo que DeviceLink usa del puerto: USB (CanalSerie) o Bluetooth (BleCanal).</summary>
        internal interface ICanal
        {
            bool IsOpen { get; }
            int ReadTimeout { get; set; }
            void Write(string texto);
            string ReadLine();
            void DiscardInBuffer();
            void Close();
        }

        private sealed class CanalSerie : ICanal
        {
            private readonly SerialPort _serie;

            public CanalSerie(string puerto)
            {
                _serie = new SerialPort(puerto, 115200, Parity.None, 8, StopBits.One)
                {
                    NewLine = "\n",
                    ReadTimeout = TimeoutMs,
                    WriteTimeout = TimeoutMs,
                    DtrEnable = false,
                    RtsEnable = false
                };
                _serie.Open();
                // El C3 solo entrega datos con DTR y RTS asertados, y el orden
                // importa: RTS solo reinicia el equipo, y DTR solo lo deja
                // armado para arrancar en modo descarga en el próximo
                // reinicio. RTS primero: reinicio normal y nada armado.
                _serie.RtsEnable = true;
                _serie.DtrEnable = true;
            }

            public bool IsOpen { get { return _serie.IsOpen; } }
            public int ReadTimeout { get { return _serie.ReadTimeout; } set { _serie.ReadTimeout = value; } }
            public void Write(string texto) { _serie.Write(texto); }
            public string ReadLine() { return _serie.ReadLine(); }
            public void DiscardInBuffer() { _serie.DiscardInBuffer(); }

            public void Close()
            {
                try
                {
                    if (_serie.IsOpen)
                    {
                        // Al revés que al abrir: si se soltara antes DTR, el
                        // equipo se reiniciaría al desconectar.
                        _serie.RtsEnable = false;
                        _serie.DtrEnable = false;
                    }
                }
                catch { }
                try { _serie.Dispose(); } catch { }
            }
        }

        private ICanal _port;
        private readonly object _lock = new object();

        /// <summary>El equipo se identifica como panel con tapa.</summary>
        public bool TieneTapa { get; private set; }

        /// <summary>Firmware propio: entiende >H. Un Flip-Flat comercial no contesta.</summary>
        public bool TieneExtensiones { get; private set; }

        /// <summary>
        /// Lo que contesta >I (firmware 1.0.0 o posterior): versión, variante
        /// (hoy solo EL) y chip (5 = ESP32-C3). Sin >I, vacío y -1: ese equipo no
        /// se puede actualizar desde la app.
        /// </summary>
        public string VersionFirmware { get; private set; }
        public string Variante { get; private set; }
        public int ChipId { get; private set; }

        public bool Actualizable { get { return ChipId >= 0; } }

        /// <summary>Firmware 2.0 o posterior: WiFi, Bluetooth, >N y >A, y web en la actualización.</summary>
        public bool TieneRed
        {
            get
            {
                Version v;
                return Version.TryParse(VersionFirmware ?? "", out v) && v.Major >= 2;
            }
        }

        /// <summary>El canal abierto es Bluetooth (y no USB).</summary>
        public bool EsBluetooth { get { lock (_lock) { return _port is BleCanal; } } }

        public bool IsOpen { get { lock (_lock) { return _port != null && _port.IsOpen; } } }

        /// <summary>
        /// Abre el puerto ("COM7" o "BLE:7CE8B1D38A1A") y espera a que conteste
        /// un panel. Si no, lo suelta. Por Bluetooth puede lanzar
        /// BlePinException: falta el PIN o el guardado no vale.
        /// </summary>
        public void Open(string puerto)
        {
            lock (_lock)
            {
                Close();
                bool bluetooth = BleCanal.EsBle(puerto);
                try
                {
                    _port = bluetooth ? (ICanal)new BleCanal(puerto) : new CanalSerie(puerto);
                    Identificar(!bluetooth);
                }
                catch
                {
                    Close();
                    throw;
                }
            }
        }

        private void Identificar(bool reinicia)
        {
            // Por USB, margen para que llegue el reinicio: lo que se conteste
            // antes no vale. Por Bluetooth no hay reinicio.
            if (reinicia) Thread.Sleep(400);

            string id = null;
            DateTime limite = DateTime.UtcNow.AddMilliseconds(EsperaArranqueMs);
            while (id == null && DateTime.UtcNow < limite)
            {
                string r = Intentar("P", 500);
                if (r != null && r.Length >= 2) id = r.Substring(0, 2);
            }

            if (id != IdSinTapa && id != IdConTapa)
                throw new TimeoutException("No AstroK panel answers on this port");

            // Las respuestas a los >P que se quedaron en cola durante el arranque.
            Thread.Sleep(200);
            _port.DiscardInBuffer();

            TieneTapa = id == IdConTapa;

            VersionFirmware = "";
            Variante = "";
            ChipId = -1;
            string ident = Intentar("I", TimeoutMs);
            string[] partes = ident != null && ident.Length > 2 ? ident.Substring(2).Split(';') : new string[0];
            int chip;
            if (partes.Length == 3 && int.TryParse(partes[2], NumberStyles.Integer, CultureInfo.InvariantCulture, out chip))
            {
                VersionFirmware = partes[0];
                Variante = partes[1];
                ChipId = chip;
            }

            // Un firmware con >I es nuestro y ya sabe >H; uno anterior, se pregunta.
            TieneExtensiones = TieneTapa && (Actualizable || Intentar("Q", TimeoutMs) != null);
        }

        public void Close()
        {
            lock (_lock)
            {
                if (_port == null) return;
                try { _port.Close(); } catch { }
                _port = null;
            }
        }

        public void Dispose() { Close(); }

        /// <summary>
        /// Manda >orden y devuelve lo que sigue a "*X" en la respuesta. Reintenta
        /// una vez: alguna respuesta se ha quedado retenida en el USB del C3, y
        /// repetir cualquiera de las órdenes que pasan por aquí es inocuo.
        /// </summary>
        private string Query(string orden)
        {
            lock (_lock)
            {
                string r = Intentar(orden, TimeoutMs) ?? Intentar(orden, TimeoutMs);
                if (r == null) throw new TimeoutException("Device does not answer >" + orden);
                return r;
            }
        }

        /// <summary>Como Query, pero sin repetir: para órdenes que reinician el equipo.</summary>
        private string QueryUnaVez(string orden)
        {
            lock (_lock)
            {
                string r = Intentar(orden, TimeoutMs);
                if (r == null) throw new TimeoutException("Device does not answer >" + orden);
                return r;
            }
        }

        private string Intentar(string orden, int timeoutMs)
        {
            // Con System. porque ASCOM tiene otra que se llama igual.
            if (_port == null || !_port.IsOpen) throw new System.InvalidOperationException("Port closed");

            // >U contesta con la calibracion, igual que >Q.
            char letra = orden[0] == 'U' ? 'Q' : orden[0];

            _port.DiscardInBuffer();
            _port.Write(">" + orden + "\n");

            // Se descarta lo que no sea la respuesta a esta orden: avisos del
            // arranque o una respuesta anterior que llega tarde.
            DateTime limite = DateTime.UtcNow.AddMilliseconds(timeoutMs);
            while (true)
            {
                int queda = (int)(limite - DateTime.UtcNow).TotalMilliseconds;
                if (queda <= 0) return null;
                try
                {
                    _port.ReadTimeout = queda;
                    string linea = _port.ReadLine().Trim();
                    if (linea.Length >= 3 && linea[0] == '*' && linea[1] == letra)
                        return linea.Substring(2);
                }
                catch (TimeoutException) { return null; }
            }
        }

        // ---- Panel ----

        public EstadoPanel LeerEstado()
        {
            string r = Query("S");
            if (r.Length != 5) throw new FormatException("Unexpected status: " + r);
            return new EstadoPanel { Moviendo = r[2] == '1', Luz = r[3] == '1', Tapa = r[4] - '0' };
        }

        public int LeerBrillo()
        {
            return int.Parse(Query("J").Substring(2), CultureInfo.InvariantCulture);
        }

        public void FijarBrillo(int brillo)
        {
            Query("B" + brillo.ToString("000", CultureInfo.InvariantCulture));
        }

        public void Encender() { Query("L"); }

        public void Apagar() { Query("D"); }

        // ---- Tapa ----

        public void AbrirTapa() { Query("O"); }

        public void CerrarTapa() { Query("C"); }

        public void PararTapa() { Query("H"); }

        // ---- Red y configuración (firmware 2.0, >N) ----

        /// <summary>La configuración del equipo en JSON (la misma de /api/setup/config).</summary>
        public string LeerConfiguracion()
        {
            return Encoding.UTF8.GetString(Convert.FromBase64String(Query("NG").Trim()));
        }

        /// <summary>false si el equipo la rechaza. La red cambia al reiniciar.</summary>
        public bool GuardarConfiguracion(string json)
        {
            return Query("NS" + Convert.ToBase64String(Encoding.UTF8.GetBytes(json))) == "OK";
        }

        /// <summary>"STA:192.168.1.50", "AP:192.168.4.1" u "OFF:0.0.0.0".</summary>
        public string EstadoRed() { return Query("NI"); }

        /// <summary>Reinicia el equipo. Al volver, el puerto ya no vale.</summary>
        public void Reiniciar() { QueryUnaVez("NR"); }

        /// <summary>Borra redes y PIN de Bluetooth y reinicia. La calibración del servo se queda.</summary>
        public void ValoresDeFabrica() { QueryUnaVez("NF"); }

        // ---- PIN de Bluetooth (>A; ver, cambiar y borrar solo por USB) ----

        /// <summary>El PIN guardado, o null si no hay.</summary>
        public string LeerPinBle()
        {
            string r = Query("AP");
            return r == "-" ? null : r;
        }

        public bool FijarPinBle(string pin) { return Query("AP" + pin) == "OK"; }

        public bool BorrarPinBle() { return Query("AR") == "OK"; }

        // ---- Actualización de firmware (>W, ver FirmwareUpdate.h del firmware) ----

        private const int Trozo = 1024;
        private const int ReintentosPorTrozo = 5;
        // Lo más que acepta >WF de una vez.
        private const int VacioMaximo = 0x10000;

        /// <summary>
        /// Graba la imagen en la partición OTA libre y reinicia el equipo con
        /// ella. Si algo falla se cancela y el equipo sigue con su firmware:
        /// hasta >WE no se cambia la partición de arranque. Todo va dentro del
        /// lock, para que ninguna consulta se cuele entre un trozo y su respuesta.
        /// Al volver, el equipo se está reiniciando y hay que cerrar el puerto.
        /// </summary>
        public void ActualizarFirmware(byte[] imagen, Action<int, int> progreso)
        {
            Actualizar(imagen, progreso, false);
        }

        /// <summary>
        /// Lo mismo para la imagen LittleFS de la web (>WB...,W). Solo la
        /// entiende el firmware 2.0 o posterior. También reinicia el equipo.
        /// </summary>
        public void ActualizarWeb(byte[] imagen, Action<int, int> progreso)
        {
            Actualizar(imagen, progreso, true);
        }

        private void Actualizar(byte[] imagen, Action<int, int> progreso, bool web)
        {
            string md5;
            using (var h = System.Security.Cryptography.MD5.Create()) md5 = Catalogo.Hex(h.ComputeHash(imagen));

            lock (_lock)
            {
                if (_port == null || !_port.IsOpen) throw new System.InvalidOperationException("Port closed");
                try
                {
                    PedirOk("WB" + imagen.Length.ToString(CultureInfo.InvariantCulture) + "," + md5 + (web ? ",W" : ""), 3000);

                    int offset = 0;
                    while (offset < imagen.Length)
                    {
                        // La web es casi toda flash vacía: los tramos a 0xFF
                        // van con >WF sin mandar los bytes.
                        int vacios = web ? ContarVacios(imagen, offset, VacioMaximo) : 0;
                        if (vacios >= Trozo)
                        {
                            vacios -= vacios % Trozo;
                            EnviarTrozo("WF" + offset.ToString("X", CultureInfo.InvariantCulture) + "," +
                                        vacios.ToString("X", CultureInfo.InvariantCulture), offset, vacios, ref offset);
                        }
                        else
                        {
                            int n = Math.Min(Trozo, imagen.Length - offset);
                            EnviarTrozo("WD" + offset.ToString("X", CultureInfo.InvariantCulture) + "," +
                                        Convert.ToBase64String(imagen, offset, n), offset, n, ref offset);
                        }
                        if (progreso != null) progreso(offset, imagen.Length);
                    }

                    // >WE comprueba el MD5 de toda la imagen antes de contestar.
                    PedirOk("WE", 15000);
                }
                catch
                {
                    try { _port.DiscardInBuffer(); _port.Write(">WA\n"); } catch { }
                    throw;
                }
            }
        }

        private static int ContarVacios(byte[] imagen, int inicio, int maximo)
        {
            int fin = Math.Min(imagen.Length, inicio + maximo);
            int i = inicio;
            while (i < fin && imagen[i] == 0xFF) i++;
            return i - inicio;
        }

        /// <summary>
        /// Si un trozo se queda sin respuesta, se pregunta con >WS cuánto lleva
        /// escrito el equipo y se sigue desde ahí.
        /// </summary>
        private void EnviarTrozo(string orden, int inicio, int n, ref int offset)
        {
            for (int intento = 1; ; intento++)
            {
                string r = RespuestaW(orden, 3000);
                if (r == "OK") { offset = inicio + n; return; }
                if (r != null && r.StartsWith("ER:") && r != "ER:BASE64")
                    throw new System.InvalidOperationException("Firmware update rejected by the device: " + r.Substring(3));
                if (intento >= ReintentosPorTrozo)
                    throw new TimeoutException("No answer from the device at offset 0x" + inicio.ToString("X"));

                int escrito;
                string s = RespuestaW("WS", 2000);
                if (s != null && int.TryParse(s, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out escrito))
                {
                    if (escrito > inicio) { offset = escrito; return; }   // llegó; se perdió el OK
                    if (escrito < inicio)
                        throw new System.InvalidOperationException("Device is behind: 0x" + escrito.ToString("X"));
                }
            }
        }

        private void PedirOk(string orden, int timeoutMs)
        {
            string r = RespuestaW(orden, timeoutMs);
            if (r != "OK")
                throw new System.InvalidOperationException("Firmware update rejected by the device: " +
                    (r == null ? "no answer" : r.StartsWith("ER:") ? r.Substring(3) : r));
        }

        /// <summary>Lo que sigue a "*W", o null si no llega a tiempo.</summary>
        private string RespuestaW(string orden, int timeoutMs)
        {
            _port.DiscardInBuffer();
            _port.Write(">" + orden + "\n");
            DateTime limite = DateTime.UtcNow.AddMilliseconds(timeoutMs);
            while (true)
            {
                int queda = (int)(limite - DateTime.UtcNow).TotalMilliseconds;
                if (queda <= 0) return null;
                try
                {
                    _port.ReadTimeout = queda;
                    string linea = _port.ReadLine().Trim();
                    if (linea.StartsWith("*W")) return linea.Substring(2);
                }
                catch (TimeoutException) { return null; }
            }
        }

        // ---- Calibración (solo con TieneExtensiones) ----

        public Calibracion LeerCalibracion() { return Calibrar("Q"); }

        public Calibracion MoverAPulso(int us)
        {
            return Calibrar("U" + us.ToString(CultureInfo.InvariantCulture));
        }

        public Calibracion GuardarCerrada() { return Calibrar("Q1"); }

        public Calibracion GuardarAbierta() { return Calibrar("Q2"); }

        private Calibracion Calibrar(string orden)
        {
            string r = Query(orden);
            string[] p = r.Substring(2).Split(',');
            if (p.Length != 3) throw new FormatException("Unexpected calibration: " + r);
            return new Calibracion
            {
                Pulso = int.Parse(p[0], CultureInfo.InvariantCulture),
                Cerrada = int.Parse(p[1], CultureInfo.InvariantCulture),
                Abierta = int.Parse(p[2], CultureInfo.InvariantCulture)
            };
        }
    }
}
