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
                    // El USB Serial/JTAG del ESP32-C3 solo entrega datos con DTR
                    // asertado. Sin estas dos líneas el equipo queda mudo.
                    DtrEnable = true,
                    RtsEnable = true
                };

                try
                {
                    _port.Open();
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
                try { if (_port.IsOpen) _port.Close(); } catch { }
                _port.Dispose();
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
            if (_port == null || !_port.IsOpen) throw new InvalidOperationException("Port closed");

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
                    if (linea.Length >= 4 && linea[0] == '*' && linea[1] == orden[0])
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
    }
}
