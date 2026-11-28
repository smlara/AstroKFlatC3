using System;
using System.Globalization;
using System.IO.Ports;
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
    /// Protocolo Alnitak (>X -> *Xiiddd, líneas acabadas en \n) por el USB del
    /// ESP32-C3, más las extensiones propias >H, >U y >Q.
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
        // OLED (unos 3 s) no atiende órdenes.
        private const int EsperaArranqueMs = 8000;

        private SerialPort _port;
        private readonly object _lock = new object();

        /// <summary>El equipo se identifica como panel con tapa.</summary>
        public bool TieneTapa { get; private set; }

        /// <summary>Firmware propio: entiende >H. Un Flip-Flat comercial no contesta.</summary>
        public bool TieneExtensiones { get; private set; }

        /// <summary>Abre el puerto y espera a que conteste un panel. Si no, lo suelta.</summary>
        public void Open(string comPort)
        {
            lock (_lock)
            {
                Close();

                _port = new SerialPort(comPort, 115200, Parity.None, 8, StopBits.One)
                {
                    NewLine = "\n",
                    ReadTimeout = TimeoutMs,
                    WriteTimeout = TimeoutMs,
                    DtrEnable = false,
                    RtsEnable = false
                };

                try
                {
                    _port.Open();
                    // El C3 solo entrega datos con DTR y RTS asertados, y el orden
                    // importa: RTS solo reinicia el equipo, y DTR solo lo deja
                    // armado para arrancar en modo descarga en el próximo
                    // reinicio. RTS primero: reinicio normal y nada armado.
                    _port.RtsEnable = true;
                    _port.DtrEnable = true;
                    Identificar();
                }
                catch
                {
                    Close();
                    throw;
                }
            }
        }

        private void Identificar()
        {
            // Margen para que llegue el reinicio: lo que se conteste antes no vale.
            Thread.Sleep(400);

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
            TieneExtensiones = TieneTapa && Intentar("Q", TimeoutMs) != null;
        }

        public void Close()
        {
            lock (_lock)
            {
                if (_port == null) return;
                try
                {
                    if (_port.IsOpen)
                    {
                        // Al revés que al abrir: si se soltara antes DTR, el
                        // equipo se reiniciaría al desconectar.
                        _port.RtsEnable = false;
                        _port.DtrEnable = false;
                    }
                }
                catch { }
                try { _port.Dispose(); } catch { }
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
                    if (linea.Length >= 4 && linea[0] == '*' && linea[1] == letra)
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
