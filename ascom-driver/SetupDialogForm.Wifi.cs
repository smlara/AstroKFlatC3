using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;

namespace ASCOM.AstroK
{
    /// <summary>
    /// Pestaña de red (firmware 2.0): redes WiFi conocidas, en orden, punto de
    /// acceso propio, WiFi y Bluetooth encendidos o no, y PIN de Bluetooth.
    /// Va por el mismo enlace que el resto (USB o Bluetooth): por la página
    /// web no se puede arreglar la WiFi si es justo la WiFi lo que falla.
    /// Los cambios de red se aplican al reiniciar, y la ventana se vuelve a
    /// conectar sola.
    /// </summary>
    public partial class SetupDialogForm
    {
        private readonly TabPage _tabRed = new TabPage { Tag = "tab.red" };
        private readonly Label _redAhora = new Label();
        private readonly LinkLabel _redWeb = new LinkLabel { Tag = "red.abrirWeb", Visible = false };
        private readonly CheckBox _chkWifi = new CheckBox { Tag = "red.wifiActivo" };
        private readonly CheckBox _chkBle = new CheckBox { Tag = "red.bleActivo" };
        private readonly Button _btnPin = new Button { Tag = "red.pinBle" };
        private readonly DataGridView _redes = new DataGridView();
        private readonly Button _subir = new Button { Tag = "red.subir" };
        private readonly Button _bajar = new Button { Tag = "red.bajar" };
        private readonly Button _quitar = new Button { Tag = "red.quitar" };
        private readonly TextBox _apNombre = new TextBox();
        private readonly TextBox _apPass = new TextBox();
        private readonly NumericUpDown _timeout = new NumericUpDown { Minimum = 100, Maximum = 60000, Increment = 100, Value = 1000 };
        private readonly NumericUpDown _vueltas = new NumericUpDown { Minimum = 1, Maximum = 100, Value = 10 };
        private readonly ComboBox _potencia = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList };
        private readonly ComboBox _potenciaAp = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList };

        // Potencias de emisión del ESP32 (wifi_power_t), en cuartos de dBm. El SuperMini
        // C3 falla a potencia alta: por defecto 7 dBm en la red y 5 dBm en el AP.
        private static readonly int[] Potencias = { 78, 68, 60, 52, 44, 34, 28, 20, 8 };
        private const int PotenciaDefecto = 28;
        private const int PotenciaApDefecto = 20;
        private readonly Button _recargar = new Button { Tag = "red.recargar" };
        private readonly Button _fabrica = new Button { Tag = "red.fabrica" };
        private readonly Button _guardarRed = new Button { Tag = "red.guardar" };

        private readonly JavaScriptSerializer _json = new JavaScriptSerializer();
        private Dictionary<string, object> _config;
        private string _ipWeb;
        private string _ultimaRed;
        private bool _leyendoRed;

        private void ConstruirRed(TabControl pestanas)
        {
            pestanas.TabPages.Add(_tabRed);

            var rotuloAhora = new Label { Tag = "red.ahora", Location = new Point(10, 12), Size = new Size(70, 20) };
            _redAhora.SetBounds(82, 12, 250, 20);
            _redAhora.Font = new Font(Font, FontStyle.Bold);
            _redWeb.SetBounds(336, 12, 130, 20);
            _redWeb.TextAlign = ContentAlignment.TopRight;
            _redWeb.LinkClicked += (o, e) =>
            {
                try { Process.Start("http://" + _ipWeb + "/"); } catch (Exception ex) { _estado.Text = ex.Message; }
            };

            _chkWifi.SetBounds(10, 38, 150, 22);
            _chkBle.SetBounds(165, 38, 175, 22);
            _btnPin.SetBounds(346, 36, 120, 26);
            _btnPin.Click += async (o, e) => await GestionarPin();

            var rotuloRedes = new Label { Tag = "red.redes", Location = new Point(10, 68), Size = new Size(456, 18) };
            _redes.SetBounds(10, 88, 374, 104);
            _redes.AllowUserToResizeRows = false;
            _redes.RowHeadersVisible = false;
            _redes.AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill;
            _redes.EditMode = DataGridViewEditMode.EditOnEnter;
            _redes.SelectionMode = DataGridViewSelectionMode.CellSelect;
            _redes.Columns.Add("ssid", "SSID");
            _redes.Columns.Add("password", "Password");
            _subir.SetBounds(390, 88, 76, 26);
            _subir.Click += (o, e) => MoverRed(-1);
            _bajar.SetBounds(390, 118, 76, 26);
            _bajar.Click += (o, e) => MoverRed(1);
            _quitar.SetBounds(390, 160, 76, 26);
            _quitar.Click += (o, e) =>
            {
                if (_redes.CurrentRow != null && !_redes.CurrentRow.IsNewRow) _redes.Rows.Remove(_redes.CurrentRow);
            };

            var grupoAp = new GroupBox { Tag = "red.apTitulo" };
            grupoAp.SetBounds(6, 196, 464, 114);
            var rotuloNombre = new Label { Tag = "red.apNombre", Location = new Point(8, 24), Size = new Size(62, 20) };
            _apNombre.SetBounds(72, 21, 150, 24);
            var rotuloPass = new Label { Tag = "red.apPass", Location = new Point(232, 24), Size = new Size(76, 20) };
            _apPass.SetBounds(310, 21, 146, 24);
            var rotuloTimeout = new Label { Tag = "red.timeout", Location = new Point(8, 55), Size = new Size(140, 20) };
            _timeout.SetBounds(150, 52, 72, 24);
            var rotuloVueltas = new Label { Tag = "red.vueltas", Location = new Point(232, 55), Size = new Size(140, 20) };
            _vueltas.SetBounds(374, 52, 60, 24);
            var rotuloPotencia = new Label { Tag = "red.potencia", Location = new Point(8, 85), Size = new Size(140, 20) };
            _potencia.SetBounds(150, 82, 80, 24);
            var rotuloPotenciaAp = new Label { Tag = "red.potenciaAp", Location = new Point(240, 85), Size = new Size(132, 20) };
            _potenciaAp.SetBounds(374, 82, 80, 24);
            foreach (int q in Potencias)
            {
                string texto = (q / 4.0).ToString("0.#") + " dBm";
                _potencia.Items.Add(texto);
                _potenciaAp.Items.Add(texto);
            }
            grupoAp.Controls.AddRange(new Control[] {
                rotuloNombre, _apNombre, rotuloPass, _apPass, rotuloTimeout, _timeout, rotuloVueltas, _vueltas,
                rotuloPotencia, _potencia, rotuloPotenciaAp, _potenciaAp });

            var nota = new Label { Tag = "red.nota", ForeColor = SystemColors.GrayText };
            nota.SetBounds(10, 314, 456, 36);

            _recargar.SetBounds(10, 352, 100, 28);
            _recargar.Click += (o, e) => RedConectada();
            _fabrica.SetBounds(116, 352, 150, 28);
            _fabrica.Click += async (o, e) => await ValoresDeFabrica();
            _guardarRed.SetBounds(296, 352, 170, 28);
            _guardarRed.Click += async (o, e) => await GuardarRed();

            _tabRed.Controls.AddRange(new Control[] {
                rotuloAhora, _redAhora, _redWeb, _chkWifi, _chkBle, _btnPin, rotuloRedes, _redes,
                _subir, _bajar, _quitar, grupoAp, nota, _recargar, _fabrica, _guardarRed });
        }

        private void RetraducirRed()
        {
            // Las columnas de la rejilla no son controles: Textos.Aplicar no llega.
            if (_redes.Columns.Count == 2)
            {
                _redes.Columns[0].HeaderText = Textos.Get("red.colSsid");
                _redes.Columns[1].HeaderText = Textos.Get("red.colPass");
            }
            if (!_conectado) _redAhora.Text = "—";
            else if (!_link.TieneRed) _redAhora.Text = Textos.Get("red.sinSoporte");
            else if (_ultimaRed != null) MostrarRedActual(_ultimaRed);
        }

        private void HabilitarRed()
        {
            bool listo = _conectado && _link.TieneRed && _config != null && !_ocupado && !_grabando && !_leyendoRed;
            foreach (Control c in new Control[] { _chkWifi, _chkBle, _redes, _subir, _bajar, _quitar,
                                                   _apNombre, _apPass, _timeout, _vueltas, _potencia, _potenciaAp,
                                                   _fabrica, _guardarRed })
                c.Enabled = listo;
            _recargar.Enabled = _conectado && _link.TieneRed && !_ocupado && !_grabando && !_leyendoRed;
            // El PIN se ve y se cambia solo por USB: quien tiene el cable tiene el equipo delante.
            _btnPin.Enabled = listo && !_link.EsBluetooth;
        }

        /// <summary>Al conectar (o al pulsar Recargar): lee la configuración y la red.</summary>
        private async void RedConectada()
        {
            _config = null;
            _ultimaRed = null;
            _redWeb.Visible = false;
            RetraducirRed();
            if (!_conectado || !_link.TieneRed)
            {
                HabilitarRed();
                return;
            }

            _leyendoRed = true;
            HabilitarRed();
            string json = null, red = null;
            bool ok = await Hablar(() =>
            {
                json = _link.LeerConfiguracion();
                red = _link.EstadoRed();
            });
            _leyendoRed = false;
            if (IsDisposed) return;

            if (ok)
            {
                try { _config = _json.Deserialize<Dictionary<string, object>>(json) ?? new Dictionary<string, object>(); }
                catch { _config = new Dictionary<string, object>(); }
                VolcarConfig();
                MostrarRedActual(red);
            }
            HabilitarRed();
        }

        private void LimpiarRed()
        {
            _config = null;
            _ultimaRed = null;
            _redWeb.Visible = false;
            _redes.Rows.Clear();
            RetraducirRed();
        }

        private void MostrarRedActual(string red)
        {
            _ultimaRed = red;
            // "STA:192.168.1.50", "AP:192.168.4.1" u "OFF:0.0.0.0"
            int sep = red == null ? -1 : red.IndexOf(':');
            string modo = sep > 0 ? red.Substring(0, sep) : "";
            _ipWeb = sep > 0 ? red.Substring(sep + 1) : "";
            if (modo == "STA") _redAhora.Text = string.Format(Textos.Get("red.modoSta"), _ipWeb);
            else if (modo == "AP") _redAhora.Text = string.Format(Textos.Get("red.modoAp"), _ipWeb);
            else _redAhora.Text = Textos.Get("red.modoOff");
            _redWeb.Visible = modo == "STA" || modo == "AP";
        }

        private void VolcarConfig()
        {
            var wifi = Seccion("wifi");
            _chkWifi.Checked = Convert.ToBoolean(Valor(wifi, "enabled", true));
            _chkBle.Checked = Convert.ToBoolean(Valor(Seccion("ble"), "enabled", true));
            _apNombre.Text = Convert.ToString(Valor(wifi, "ap_name", ""));
            _apPass.Text = Convert.ToString(Valor(wifi, "ap_password", ""));
            _timeout.Value = Acotar(_timeout, Convert.ToInt32(Valor(wifi, "timeout_ms", 1000)));
            _vueltas.Value = Acotar(_vueltas, Convert.ToInt32(Valor(wifi, "retries", 10)));
            _potencia.SelectedIndex = IndicePotencia(Convert.ToInt32(Valor(wifi, "tx_power", PotenciaDefecto)));
            _potenciaAp.SelectedIndex = IndicePotencia(Convert.ToInt32(Valor(wifi, "ap_tx_power", PotenciaApDefecto)));

            _redes.Rows.Clear();
            var redes = Valor(wifi, "networks", null) as ArrayList;
            if (redes == null) return;
            foreach (object item in redes)
            {
                var red = item as Dictionary<string, object>;
                if (red != null)
                    _redes.Rows.Add(Convert.ToString(Valor(red, "ssid", "")), Convert.ToString(Valor(red, "password", "")));
            }
        }

        private void MoverRed(int sentido)
        {
            DataGridViewRow fila = _redes.CurrentRow;
            if (fila == null || fila.IsNewRow) return;
            int i = fila.Index, destino = i + sentido;
            // La fila "nueva" del final no cuenta.
            if (destino < 0 || destino >= _redes.Rows.Count - (_redes.AllowUserToAddRows ? 1 : 0)) return;
            _redes.EndEdit();
            _redes.Rows.RemoveAt(i);
            _redes.Rows.Insert(destino, fila);
            _redes.CurrentCell = _redes.Rows[destino].Cells[_redes.CurrentCell != null ? _redes.CurrentCell.ColumnIndex : 0];
        }

        private async Task GuardarRed()
        {
            _redes.EndEdit();
            string pass = _apPass.Text;
            if (pass.Length > 0 && pass.Length < 8)
            {
                MessageBox.Show(this, Textos.Get("red.passCorta"), Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            // Apagar el canal por el que se está conectado deja sin él al reiniciar.
            if (_link.EsBluetooth && !_chkBle.Checked && !Preguntar(Textos.Get("red.confirmarSinBle"), MessageBoxIcon.Warning))
                return;
            if (!_chkWifi.Checked && Convert.ToBoolean(Valor(Seccion("wifi"), "enabled", true)) &&
                !Preguntar(Textos.Get("red.confirmarSinWifi"), MessageBoxIcon.Question))
                return;

            var wifi = Seccion("wifi");
            wifi["enabled"] = _chkWifi.Checked;
            wifi["ap_name"] = _apNombre.Text.Trim();
            wifi["ap_password"] = pass;
            wifi["timeout_ms"] = (int)_timeout.Value;
            wifi["retries"] = (int)_vueltas.Value;
            wifi["tx_power"] = Potencias[Math.Max(0, _potencia.SelectedIndex)];
            wifi["ap_tx_power"] = Potencias[Math.Max(0, _potenciaAp.SelectedIndex)];
            var redes = new List<object>();
            foreach (DataGridViewRow fila in _redes.Rows)
            {
                if (fila.IsNewRow) continue;
                string ssid = Convert.ToString(fila.Cells[0].Value ?? "").Trim();
                if (ssid.Length == 0) continue;
                redes.Add(new Dictionary<string, object> {
                    { "ssid", ssid },
                    { "password", Convert.ToString(fila.Cells[1].Value ?? "") }
                });
            }
            wifi["networks"] = redes;
            Seccion("ble")["enabled"] = _chkBle.Checked;

            string json = _json.Serialize(_config);
            bool aceptada = false;
            if (!await Hablar(() => aceptada = _link.GuardarConfiguracion(json))) return;
            if (!aceptada)
            {
                MessageBox.Show(this, Textos.Get("red.rechazada"), Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            await ReiniciarYReconectar(() => _link.Reiniciar(), "red.reiniciando");
        }

        private async Task ValoresDeFabrica()
        {
            if (!Preguntar(Textos.Get("red.confirmarFabrica"), MessageBoxIcon.Warning)) return;
            await ReiniciarYReconectar(() => _link.ValoresDeFabrica(), "red.reiniciandoFabrica");
        }

        /// <summary>
        /// Manda una orden que reinicia el equipo y espera a que vuelva para
        /// conectarse otra vez (por el mismo puerto o el mismo Bluetooth).
        /// </summary>
        private async Task ReiniciarYReconectar(Action orden, string claveEstado)
        {
            string puerto = PuertoElegido();
            _timer.Stop();
            if (!await Hablar(orden))
            {
                if (_conectado) _timer.Start();
                return;
            }

            _ocupado = true;
            _conectado = false;
            _ultimo = null;
            _calibracion = null;
            LimpiarRed();
            _estado.Text = Textos.Get(claveEstado);
            Retraducir();
            Habilitar();

            bool vuelto = await Task.Run(() => EsperarReinicio(puerto));
            _ocupado = false;
            if (IsDisposed) return;
            if (!vuelto)
            {
                _estado.Text = Textos.Get("red.noVuelve");
                Retraducir();
                Habilitar();
                return;
            }

            _conectado = true;
            _fallos = 0;
            _estado.Text = string.Format(Textos.Get("panel.conectado"), puerto);
            Retraducir();
            FirmwareConectado();
            RedConectada();
            _timer.Start();
            await Sondear();
        }

        /// <summary>Ver, cambiar o borrar el PIN de Bluetooth del equipo. Solo por USB.</summary>
        private async Task GestionarPin()
        {
            string actual = null;
            if (!await Hablar(() => actual = _link.LeerPinBle())) return;

            using (var f = new Form
            {
                Text = Text,
                FormBorderStyle = FormBorderStyle.FixedDialog,
                StartPosition = FormStartPosition.CenterParent,
                MinimizeBox = false,
                MaximizeBox = false,
                ShowInTaskbar = false,
                Font = Font,
                ClientSize = new Size(380, 150)
            })
            {
                var lbl = new Label
                {
                    Text = actual == null ? Textos.Get("ble.pinNinguno") : string.Format(Textos.Get("ble.pinActual"), actual),
                    Location = new Point(12, 12), Size = new Size(356, 40)
                };
                var lblNuevo = new Label { Text = Textos.Get("ble.pinCambiar"), Location = new Point(12, 62), Size = new Size(150, 20) };
                var txt = new TextBox { Location = new Point(165, 58), Size = new Size(70, 26), MaxLength = 4, Font = new Font(Font.FontFamily, 12) };
                var guardar = new Button { Text = Textos.Get("ble.pinGuardar"), Location = new Point(245, 57), Size = new Size(123, 28), Enabled = false, DialogResult = DialogResult.OK };
                var borrar = new Button { Text = Textos.Get("ble.pinBorrar"), Location = new Point(12, 110), Size = new Size(150, 28), DialogResult = DialogResult.Abort, Enabled = actual != null };
                var cerrar = new Button { Text = Textos.Get("ventana.cancelar"), Location = new Point(288, 110), Size = new Size(80, 28), DialogResult = DialogResult.Cancel };
                txt.TextChanged += (s, e) => guardar.Enabled = PinesBle.Valido(txt.Text);
                f.Controls.AddRange(new Control[] { lbl, lblNuevo, txt, guardar, borrar, cerrar });
                f.AcceptButton = guardar;
                f.CancelButton = cerrar;

                DialogResult r = f.ShowDialog(this);
                bool hecho = false;
                if (r == DialogResult.OK)
                {
                    string pin = txt.Text;
                    if (!await Hablar(() => hecho = _link.FijarPinBle(pin))) return;
                    MessageBox.Show(this, hecho ? string.Format(Textos.Get("ble.pinGuardado"), pin) : Textos.Get("ble.pinError"),
                                    Text, MessageBoxButtons.OK, hecho ? MessageBoxIcon.Information : MessageBoxIcon.Warning);
                }
                else if (r == DialogResult.Abort)
                {
                    if (!await Hablar(() => hecho = _link.BorrarPinBle())) return;
                    MessageBox.Show(this, Textos.Get(hecho ? "ble.pinBorrado" : "ble.pinError"),
                                    Text, MessageBoxButtons.OK, hecho ? MessageBoxIcon.Information : MessageBoxIcon.Warning);
                }
            }
        }

        /// <summary>
        /// Pide el PIN de Bluetooth del equipo, o uno nuevo si aún no tiene.
        /// null si se cancela.
        /// </summary>
        private string PedirPin(bool nuevo, bool incorrecto)
        {
            using (var f = new Form
            {
                Text = Text,
                FormBorderStyle = FormBorderStyle.FixedDialog,
                StartPosition = FormStartPosition.CenterParent,
                MinimizeBox = false,
                MaximizeBox = false,
                ShowInTaskbar = false,
                Font = Font,
                ClientSize = new Size(360, 150)
            })
            {
                string texto = Textos.Get(nuevo ? "ble.pinNuevo" : "ble.pinPedir");
                if (incorrecto) texto = Textos.Get("ble.pinIncorrecto") + " " + texto;
                var lbl = new Label { Text = texto, Location = new Point(12, 12), Size = new Size(336, 52) };
                var txt = new TextBox { Location = new Point(12, 70), Size = new Size(90, 30), MaxLength = 4, Font = new Font(Font.FontFamily, 14) };
                var ok = new Button { Text = Textos.Get("ventana.aceptar"), Location = new Point(178, 112), Size = new Size(80, 28), DialogResult = DialogResult.OK, Enabled = false };
                var cancelar = new Button { Text = Textos.Get("ventana.cancelar"), Location = new Point(268, 112), Size = new Size(80, 28), DialogResult = DialogResult.Cancel };
                txt.TextChanged += (s, e) => ok.Enabled = PinesBle.Valido(txt.Text);
                f.Controls.AddRange(new Control[] { lbl, txt, ok, cancelar });
                f.AcceptButton = ok;
                f.CancelButton = cancelar;
                return f.ShowDialog(this) == DialogResult.OK ? txt.Text : null;
            }
        }

        private Dictionary<string, object> Seccion(string nombre)
        {
            if (_config == null) _config = new Dictionary<string, object>();
            object s;
            if (_config.TryGetValue(nombre, out s) && s is Dictionary<string, object>) return (Dictionary<string, object>)s;
            var nueva = new Dictionary<string, object>();
            _config[nombre] = nueva;
            return nueva;
        }

        private static object Valor(Dictionary<string, object> d, string clave, object porDefecto)
        {
            object v;
            return d != null && d.TryGetValue(clave, out v) && v != null ? v : porDefecto;
        }

        // La potencia guardada, o la más cercana de la lista si es otra.
        private static int IndicePotencia(int cuartos)
        {
            int mejor = 0;
            for (int i = 1; i < Potencias.Length; i++)
                if (Math.Abs(Potencias[i] - cuartos) < Math.Abs(Potencias[mejor] - cuartos)) mejor = i;
            return mejor;
        }

        private static decimal Acotar(NumericUpDown control, int valor)
        {
            return Math.Max(control.Minimum, Math.Min(control.Maximum, valor));
        }
    }
}
