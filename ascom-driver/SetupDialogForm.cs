using System;
using System.Collections.Generic;
using System.Drawing;
using System.Reflection;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ASCOM.AstroK
{
    /// <summary>
    /// Ventana del panel: conexión (USB o Bluetooth), luz, tapa, calibración
    /// del servo y, en otras pestañas, red (SetupDialogForm.Wifi.cs) y
    /// actualización del firmware (SetupDialogForm.Firmware.cs). La usan
    /// el driver (botón del engranaje, con él desconectado) y la aplicación
    /// independiente. Abre su propia conexión y no toca la plataforma ASCOM.
    ///
    /// El puerto serie se usa siempre fuera del hilo de la ventana: una
    /// respuesta perdida tarda segundos en darse por perdida.
    /// </summary>
    public partial class SetupDialogForm : Form
    {
        private const int PulsoCentral = 1500;
        private const int MaxFallosSondeo = 3;

        private readonly DeviceLink _link = new DeviceLink();
        private readonly bool _standalone;

        private readonly ComboBox _puertos = new ComboBox();
        private readonly Button _buscar = new Button { Tag = "panel.buscar" };
        private readonly Button _conectar = new Button { Tag = "panel.conectar" };
        private readonly Label _estado = new Label();

        private readonly TabControl _pestanas = new TabControl();
        private readonly TabPage _tabPanel = new TabPage { Tag = "tab.panel" };

        private readonly GroupBox _grupoLuz = new GroupBox { Tag = "luz.titulo" };
        private readonly TrackBar _brillo = new TrackBar();
        private readonly NumericUpDown _brilloNum = new NumericUpDown();
        private readonly Button _encender = new Button { Tag = "luz.encender" };
        private readonly Button _apagar = new Button { Tag = "luz.apagar" };
        private readonly Label _luz = new Label();

        private readonly GroupBox _grupoTapa = new GroupBox { Tag = "tapa.titulo" };
        private readonly Button _abrir = new Button { Tag = "tapa.abrir" };
        private readonly Button _cerrar = new Button { Tag = "tapa.cerrar" };
        private readonly Button _parar = new Button { Tag = "tapa.parar" };
        private readonly Label _tapa = new Label();

        private readonly GroupBox _grupoCalibrar = new GroupBox { Tag = "cal.titulo" };
        private readonly Label _pulsos = new Label();
        private readonly List<Button> _saltos = new List<Button>();
        private readonly Button _centro = new Button { Tag = "cal.centro" };
        private readonly Button _guardarCerrada = new Button { Tag = "cal.guardarCerrada" };
        private readonly Button _guardarAbierta = new Button { Tag = "cal.guardarAbierta" };

        private readonly ComboBox _idioma = new ComboBox();
        private readonly Label _version = new Label();
        private readonly Button _aceptar = new Button();
        private readonly Timer _timer = new Timer { Interval = 300 };

        private bool _conectado;
        private bool _ocupado;        // buscando o conectando
        private bool _sondeando;
        private bool _ordenando;
        private int _fallos;
        private EstadoPanel _ultimo;
        private Calibracion _calibracion;

        private bool _refrescando;    // el cambio de brillo viene del equipo, no de la persona
        private int? _brilloPendiente;
        private bool _enviandoBrillo;
        private DateTime _brilloTocado;

        public string ComPort { get; private set; }

        public SetupDialogForm(string comPort) : this(comPort, false) { }

        public SetupDialogForm(string comPort, bool standalone)
        {
            ComPort = comPort;
            _standalone = standalone;

            SuspendLayout();
            AutoScaleDimensions = new SizeF(96F, 96F);
            AutoScaleMode = AutoScaleMode.Dpi;
            Tag = standalone ? "ventana.tituloStandalone" : "ventana.titulo";
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = standalone;
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 9F);
            ClientSize = new Size(500, 545);
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("ASCOM.AstroK.AstroKPanel.ico"))
            {
                if (s != null) Icon = new Icon(s);
            }

            ConstruirConexion(comPort);
            _pestanas.SetBounds(6, 86, 488, 412);
            _pestanas.TabPages.Add(_tabPanel);
            Controls.Add(_pestanas);
            ConstruirLuz();
            ConstruirTapa();
            ConstruirCalibracion();
            ConstruirRed(_pestanas);
            ConstruirFirmware(_pestanas);
            ConstruirPie();
            ResumeLayout(false);
            PerformLayout();

            Retraducir();
            Habilitar();

            _timer.Tick += async (o, e) => await Sondear();
            Shown += async (o, e) =>
            {
                ConsultarCatalogo(false);
                if (_standalone) await BuscarYConectar();
            };
            // Abrir el puerto no se puede interrumpir (unos segundos como mucho),
            // y cortar una grabación dejaría el envío a medias.
            FormClosing += (o, e) =>
            {
                if (_grabando)
                    MessageBox.Show(this, Textos.Get("fw.noCerrar"), Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                if (_ocupado || _grabando) e.Cancel = true;
            };
            FormClosed += (o, e) => { _conectado = false; _timer.Dispose(); _link.Dispose(); };
        }

        #region Construcción

        private void ConstruirConexion(string comPort)
        {
            var rotulo = new Label { Tag = "panel.puerto", Location = new Point(12, 19), Size = new Size(80, 20) };
            _puertos.SetBounds(95, 16, 185, 24);
            foreach (string p in BuscadorEquipos.TodosLosPuertos()) _puertos.Items.Add(p);
            _puertos.Text = comPort;

            _buscar.SetBounds(290, 15, 90, 26);
            _buscar.Click += async (o, e) => await Buscar();
            _conectar.SetBounds(388, 15, 100, 26);
            _conectar.Click += async (o, e) => { if (_conectado) Desconectar(""); else await Conectar(); };
            _estado.SetBounds(12, 48, 476, 34);
            Controls.AddRange(new Control[] { rotulo, _puertos, _buscar, _conectar, _estado });
        }

        private void ConstruirLuz()
        {
            _grupoLuz.SetBounds(6, 6, 468, 100);
            _brillo.Maximum = 100;
            _brillo.TickFrequency = 10;
            _brillo.LargeChange = 10;
            _brillo.SetBounds(8, 20, 380, 45);
            _brilloNum.Maximum = 100;
            _brilloNum.SetBounds(392, 24, 55, 24);
            var porCiento = new Label { Text = "%", Location = new Point(450, 27), Size = new Size(20, 20) };
            _brillo.ValueChanged += (o, e) => BrilloCambiado(_brillo.Value);
            _brilloNum.ValueChanged += (o, e) => BrilloCambiado((int)_brilloNum.Value);

            _encender.SetBounds(12, 66, 100, 26);
            _encender.Click += async (o, e) => await Encender();
            _apagar.SetBounds(120, 66, 100, 26);
            _apagar.Click += async (o, e) => await Ordenar(() => _link.Apagar());
            _luz.SetBounds(235, 71, 230, 20);
            _grupoLuz.Controls.AddRange(new Control[] { _brillo, _brilloNum, porCiento, _encender, _apagar, _luz });
            _tabPanel.Controls.Add(_grupoLuz);
        }

        private void ConstruirTapa()
        {
            _grupoTapa.SetBounds(6, 112, 468, 64);
            _abrir.SetBounds(12, 25, 85, 28);
            _abrir.Click += async (o, e) => await Ordenar(() => _link.AbrirTapa());
            _cerrar.SetBounds(103, 25, 85, 28);
            _cerrar.Click += async (o, e) => await Ordenar(() => _link.CerrarTapa());
            _parar.SetBounds(194, 25, 100, 28);
            _parar.BackColor = Color.Firebrick;
            _parar.ForeColor = Color.White;
            _parar.FlatStyle = FlatStyle.Flat;
            // Sin pasar por Ordenar: la parada no espera a que acabe otra orden.
            _parar.Click += async (o, e) => await Hablar(() => _link.PararTapa());
            _tapa.SetBounds(305, 31, 165, 20);
            _grupoTapa.Controls.AddRange(new Control[] { _abrir, _cerrar, _parar, _tapa });
            _tabPanel.Controls.Add(_grupoTapa);
        }

        private void ConstruirCalibracion()
        {
            _grupoCalibrar.SetBounds(6, 182, 468, 188);
            var ayuda = new Label { Tag = "cal.ayuda", Location = new Point(12, 22), Size = new Size(452, 50) };
            _pulsos.SetBounds(12, 76, 452, 20);

            int x = 12;
            foreach (int salto in new[] { -200, -50, -10, 10, 50, 200 })
            {
                int delta = salto;
                var b = new Button { Text = salto.ToString("+0;-0") };
                b.SetBounds(x, 102, 68, 28);
                b.Click += async (o, e) => await Saltar(delta);
                _saltos.Add(b);
                _grupoCalibrar.Controls.Add(b);
                x += 76;
            }

            _centro.SetBounds(12, 146, 120, 28);
            _centro.Click += async (o, e) => await IrAlCentro();
            _guardarCerrada.SetBounds(140, 146, 158, 28);
            _guardarCerrada.Click += async (o, e) => await Guardar(true);
            _guardarAbierta.SetBounds(306, 146, 158, 28);
            _guardarAbierta.Click += async (o, e) => await Guardar(false);
            _grupoCalibrar.Controls.AddRange(new Control[] { ayuda, _pulsos, _centro, _guardarCerrada, _guardarAbierta });
            _tabPanel.Controls.Add(_grupoCalibrar);
        }

        private void ConstruirPie()
        {
            var rotulo = new Label { Tag = "ventana.idioma", Location = new Point(12, 511), Size = new Size(64, 20) };
            _idioma.DropDownStyle = ComboBoxStyle.DropDownList;
            _idioma.SetBounds(78, 507, 90, 24);
            foreach (string i in Textos.Idiomas) _idioma.Items.Add(Textos.NombreIdioma(i));
            _idioma.SelectedIndex = Array.IndexOf(Textos.Idiomas, Textos.Idioma);
            _idioma.SelectedIndexChanged += (o, e) =>
            {
                Textos.Cargar(Textos.Idiomas[_idioma.SelectedIndex]);
                _estado.Text = "";
                Retraducir();
            };

            _version.SetBounds(180, 511, 110, 20);
            _appNueva.SetBounds(180, 511, 212, 20);
            _version.ForeColor = SystemColors.GrayText;
            _version.Text = "v" + Assembly.GetExecutingAssembly().GetName().Version.ToString(3);
            Controls.AddRange(new Control[] { rotulo, _idioma, _version, _appNueva });

            var cancelar = new Button { Tag = _standalone ? "ventana.cerrar" : "ventana.cancelar" };
            cancelar.SetBounds(398, 506, 90, 28);
            cancelar.Click += (o, e) => { DialogResult = DialogResult.Cancel; Close(); };
            Controls.Add(cancelar);

            if (_standalone) return;

            _aceptar.Tag = "ventana.aceptar";
            _aceptar.SetBounds(300, 506, 90, 28);
            _aceptar.Click += (o, e) =>
            {
                ComPort = PuertoElegido();
                DialogResult = DialogResult.OK;
            };
            Controls.Add(_aceptar);
            AcceptButton = _aceptar;
            CancelButton = cancelar;
        }

        #endregion

        #region Conexión

        private string PuertoElegido()
        {
            var panel = _puertos.SelectedItem as PanelEncontrado;
            return panel != null ? panel.Puerto : _puertos.Text.Trim().ToUpperInvariant();
        }

        private async Task BuscarYConectar()
        {
            // Un puerto pasado al arrancar manda sobre la búsqueda.
            if (PuertoElegido().Length == 0 && await Buscar() != 1) return;
            if (!IsDisposed) await Conectar();
        }

        /// <summary>Devuelve cuántos paneles ha encontrado.</summary>
        private async Task<int> Buscar()
        {
            Ocupar(true, "panel.buscando");

            List<PanelEncontrado> paneles = null;
            string error = null;
            try { paneles = await Task.Run(() => BuscadorEquipos.Buscar()); }
            catch (Exception ex) { error = ex.Message; }

            if (IsDisposed) return 0;
            Ocupar(false, null);

            if (error != null)
            {
                _estado.Text = error;
                return 0;
            }
            if (paneles.Count == 0)
            {
                _estado.Text = Textos.Get("panel.ninguno");
                return 0;
            }

            _puertos.Items.Clear();
            foreach (PanelEncontrado p in paneles) _puertos.Items.Add(p);
            _puertos.SelectedIndex = 0;
            _estado.Text = string.Format(Textos.Get("panel.encontrados"), paneles.Count);
            return paneles.Count;
        }

        private async Task Conectar()
        {
            string puerto = PuertoElegido();
            if (puerto.Length == 0)
            {
                _estado.Text = Textos.Get("panel.eligePuerto");
                return;
            }

            Ocupar(true, "panel.conectando");
            string error = null;
            BlePinException faltaPin = null;
            try { await Task.Run(() => _link.Open(puerto)); }
            catch (BlePinException ex) { faltaPin = ex; error = ex.Message; }
            catch (TimeoutException) { error = Textos.Get("panel.noContesta"); }
            catch (Exception ex) { error = ex.Message; }

            if (IsDisposed) return;
            _conectado = error == null;
            _fallos = 0;
            Ocupar(false, null);
            _estado.Text = error == null
                ? string.Format(Textos.Get("panel.conectado"), puerto)
                : puerto + ": " + error;

            if (_conectado)
            {
                FirmwareConectado();
                RellenarLista();
                RedConectada();
                _timer.Start();
                await Sondear();
            }
            else if (faltaPin != null)
            {
                // Bluetooth sin PIN, o con uno que ya no vale: se pide y se
                // vuelve a conectar. Cancelar deja la ventana desconectada.
                string pin = PedirPin(!faltaPin.PinDefinido, faltaPin.Incorrecto);
                if (pin != null)
                {
                    PinesBle.Guardar(BleCanal.Direccion(puerto), pin);
                    await Conectar();
                }
            }
        }

        private void Desconectar(string motivo)
        {
            _timer.Stop();
            _conectado = false;
            _ultimo = null;
            _calibracion = null;
            _brilloPendiente = null;
            _estado.Text = motivo;
            MostrarEquipo();
            RellenarLista();
            LimpiarRed();
            // Puede esperar a que acabe una orden en curso.
            _ocupado = true;
            Habilitar();
            Task.Run(() => _link.Close()).ContinueWith(t =>
            {
                if (IsDisposed) return;
                _ocupado = false;
                Retraducir();
                Habilitar();
            }, TaskScheduler.FromCurrentSynchronizationContext());
        }

        private void Ocupar(bool ocupado, string clave)
        {
            _ocupado = ocupado;
            if (clave != null) _estado.Text = Textos.Get(clave);
            Habilitar();
        }

        #endregion

        #region Órdenes

        /// <summary>Ejecuta fuera del hilo de la ventana. false si ha fallado.</summary>
        private async Task<bool> Hablar(Action accion)
        {
            try
            {
                await Task.Run(accion);
                return true;
            }
            catch (Exception ex)
            {
                // Si ya se ha desconectado, el fallo es de esperar.
                if (IsDisposed || !_conectado) return false;
                if (ex is TimeoutException || ex is FormatException)
                    _estado.Text = Textos.Get("panel.noContesta");
                else
                    Desconectar(string.Format(Textos.Get("panel.perdido"), ex.Message));
                return false;
            }
        }

        private async Task<bool> Ordenar(Action accion)
        {
            _ordenando = true;
            Habilitar();
            bool ok = await Hablar(accion);
            _ordenando = false;
            if (IsDisposed) return false;
            if (ok && _conectado) _estado.Text = "";
            Habilitar();
            await Sondear();
            return ok;
        }

        private async Task Encender()
        {
            // A cero no se vería nada: por defecto, al máximo.
            if (_brillo.Value == 0) PonerBrillo(100);
            int brillo = AEquipo(_brillo.Value);
            _brilloPendiente = null;
            _brilloTocado = DateTime.UtcNow;
            bool luz = false;
            // El brillo antes que la luz, para no dar un fogonazo con el anterior.
            bool ok = await Ordenar(() =>
            {
                _link.FijarBrillo(brillo);
                _link.Encender();
                luz = _link.LeerEstado().Luz;
            });
            if (ok && !luz && !IsDisposed) _estado.Text = Textos.Get("msg.tapaNoCerrada");
        }

        private async void BrilloCambiado(int valor)
        {
            if (_refrescando) return;
            PonerBrillo(valor);
            _brilloTocado = DateTime.UtcNow;
            if (!_conectado) return;

            // Al arrastrar llegan muchos valores: solo se manda el último.
            _brilloPendiente = valor;
            if (_enviandoBrillo) return;
            _enviandoBrillo = true;
            while (_conectado && _brilloPendiente != null)
            {
                int enviar = AEquipo(_brilloPendiente.Value);
                _brilloPendiente = null;
                if (!await Hablar(() => _link.FijarBrillo(enviar))) break;
            }
            _enviandoBrillo = false;
        }

        private void PonerBrillo(int valor)
        {
            _refrescando = true;
            _brillo.Value = valor;
            _brilloNum.Value = valor;
            _refrescando = false;
        }

        // El equipo (y ASCOM) trabajan de 0 a 255; la ventana, en tanto por ciento.
        private static int AEquipo(int porcentaje)
        {
            return (porcentaje * DeviceLink.BrilloMaximo + 50) / 100;
        }

        private static int APorcentaje(int brillo)
        {
            return (brillo * 100 + DeviceLink.BrilloMaximo / 2) / DeviceLink.BrilloMaximo;
        }

        private async Task Saltar(int delta)
        {
            if (_calibracion == null || _calibracion.Pulso == 0) return;
            int destino = Math.Max(DeviceLink.PulsoMinimo,
                                   Math.Min(DeviceLink.PulsoMaximo, _calibracion.Pulso + delta));
            await Ordenar(() => _link.MoverAPulso(destino));
        }

        private async Task IrAlCentro()
        {
            if (!Confirmar("cal.confirmaCentro")) return;
            await Ordenar(() => _link.MoverAPulso(PulsoCentral));
        }

        private async Task Guardar(bool cerrada)
        {
            if (!Confirmar(cerrada ? "cal.confirmaCerrada" : "cal.confirmaAbierta")) return;

            bool guardado = false;
            bool ok = await Ordenar(() =>
            {
                Calibracion c = cerrada ? _link.GuardarCerrada() : _link.GuardarAbierta();
                // Con el servo en movimiento el equipo contesta, pero no guarda.
                guardado = c.Pulso != 0 && (cerrada ? c.Cerrada : c.Abierta) == c.Pulso;
            });
            if (ok && !IsDisposed) _estado.Text = Textos.Get(guardado ? "cal.guardado" : "cal.noGuardado");
        }

        private bool Confirmar(string clave)
        {
            return MessageBox.Show(this, Textos.Get(clave), Text, MessageBoxButtons.OKCancel,
                                   MessageBoxIcon.Warning) == DialogResult.OK;
        }

        #endregion

        #region Estado en vivo

        private async Task Sondear()
        {
            if (!_conectado || _sondeando || _grabando) return;
            _sondeando = true;

            EstadoPanel estado = null;
            Calibracion cal = null;
            int brillo = 0;
            DateTime inicio = DateTime.UtcNow;
            bool ok = await Hablar(() =>
            {
                estado = _link.LeerEstado();
                brillo = _link.LeerBrillo();
                if (_link.TieneExtensiones) cal = _link.LeerCalibracion();
            });

            _sondeando = false;
            if (IsDisposed || !_conectado || _grabando) return;

            if (!ok)
            {
                if (++_fallos >= MaxFallosSondeo) Desconectar(Textos.Get("panel.noContesta"));
                return;
            }

            _fallos = 0;
            _ultimo = estado;
            _calibracion = cal;
            // El encoder del equipo también cambia el brillo; no se pisa el que
            // se está eligiendo aquí.
            if (_brilloPendiente == null && !_enviandoBrillo && !_brillo.Capture && !_brilloNum.ContainsFocus &&
                inicio > _brilloTocado.AddMilliseconds(300))
                PonerBrillo(APorcentaje(brillo));

            MostrarEstado();
            Habilitar();
        }

        private void MostrarEstado()
        {
            if (_ultimo == null)
            {
                _luz.Text = _tapa.Text = _pulsos.Text = "";
                return;
            }

            _luz.Text = Textos.Get(_ultimo.Luz ? "luz.encendida" : "luz.apagada");

            string tapa;
            if (!_link.TieneTapa) tapa = "tapa.sin";
            else if (_ultimo.Moviendo) tapa = "tapa.moviendo";
            else if (_ultimo.Tapa == 1) tapa = "tapa.cerrada";
            else if (_ultimo.Tapa == 2) tapa = "tapa.abierta";
            else if (_ultimo.Tapa == 3) tapa = "tapa.sinCalibrar";
            else tapa = "tapa.desconocida";
            _tapa.Text = Textos.Get(tapa);

            _pulsos.Text = _calibracion == null
                ? ""
                : string.Format(Textos.Get("cal.pulsos"), Pulso(_calibracion.Pulso),
                                Pulso(_calibracion.Cerrada), Pulso(_calibracion.Abierta));
        }

        private static string Pulso(int us)
        {
            return us == 0 ? "-" : us + " µs";
        }

        private void Retraducir()
        {
            _conectar.Tag = _conectado ? "panel.desconectar" : "panel.conectar";
            Textos.Aplicar(this);
            MostrarEstado();
            RetraducirFirmware();
            RetraducirRed();
        }

        private void Habilitar()
        {
            string clave = _conectado ? "panel.desconectar" : "panel.conectar";
            if ((string)_conectar.Tag != clave) Retraducir();

            bool listo = _conectado && _ultimo != null;
            bool libre = listo && !_ordenando;
            bool quieta = libre && !_ultimo.Moviendo;
            bool calibrable = quieta && _calibracion != null;

            _puertos.Enabled = _buscar.Enabled = !_conectado && !_ocupado && !_grabando;
            _conectar.Enabled = _aceptar.Enabled = !_ocupado && !_grabando;
            _idioma.Enabled = !_grabando;
            HabilitarFirmware();
            HabilitarRed();
            if (_grabando) listo = libre = quieta = calibrable = false;

            _brillo.Enabled = _brilloNum.Enabled = listo;
            _encender.Enabled = _apagar.Enabled = libre;

            _abrir.Enabled = _cerrar.Enabled = libre && _link.TieneTapa;
            _parar.Enabled = listo && _link.TieneExtensiones;

            foreach (Button b in _saltos) b.Enabled = calibrable && _calibracion.Pulso != 0;
            // Solo la primera vez: después ya se sabe dónde está el servo.
            _centro.Enabled = calibrable && _calibracion.Pulso == 0;
            _guardarCerrada.Enabled = _guardarAbierta.Enabled = calibrable && _calibracion.Pulso != 0;
        }

        #endregion
    }
}
