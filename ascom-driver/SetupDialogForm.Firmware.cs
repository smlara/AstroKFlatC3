using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ASCOM.AstroK
{
    /// <summary>
    /// Pestaña de firmware: elegir una imagen de internet (bin/fw.php en
    /// astrok.eu) o de un fichero y grabarla por USB. Y el aviso de app nueva.
    /// </summary>
    public partial class SetupDialogForm
    {
        private readonly TabPage _tabFirmware = new TabPage { Tag = "tab.firmware" };
        private readonly Label _fwEquipo = new Label();
        private readonly Button _fwBuscar = new Button { Tag = "fw.buscar" };
        private readonly Label _fwInternet = new Label();
        private readonly ListView _fwLista = new ListView();
        private readonly Button _fwAbrir = new Button { Tag = "fw.abrir" };
        private readonly Label _fwElegido = new Label();
        private readonly Button _fwGrabar = new Button { Tag = "fw.grabar" };
        private readonly ProgressBar _fwProgreso = new ProgressBar();
        private readonly Label _fwEstado = new Label();
        private readonly LinkLabel _appNueva = new LinkLabel { Visible = false };

        private bool _grabando;
        private bool _consultando;
        private List<FirmwareRemoto> _catalogo;
        private FirmwareRemoto _remoto;
        private ImagenFirmware _local;
        private AppRemota _app;

        private void ConstruirFirmware(TabControl pestanas)
        {
            pestanas.TabPages.Add(_tabFirmware);
            _fwEquipo.SetBounds(10, 10, 456, 34);
            _fwEquipo.Font = new Font(Font, FontStyle.Bold);

            var internet = new GroupBox { Tag = "fw.internetTitulo" };
            internet.SetBounds(6, 48, 464, 172);
            _fwBuscar.SetBounds(10, 22, 150, 26);
            _fwBuscar.Click += (o, e) => ConsultarCatalogo(true);
            _fwInternet.SetBounds(168, 27, 290, 20);
            _fwInternet.ForeColor = SystemColors.GrayText;
            _fwLista.SetBounds(10, 54, 444, 108);
            _fwLista.View = View.Details;
            _fwLista.FullRowSelect = true;
            _fwLista.MultiSelect = false;
            _fwLista.HideSelection = false;
            _fwLista.ShowItemToolTips = true;
            foreach (var c in new[] { Tuple.Create("fw.colVersion", 60), Tuple.Create("fw.colVariante", 62),
                                      Tuple.Create("fw.colFecha", 80), Tuple.Create("fw.colDescripcion", 238) })
                _fwLista.Columns.Add(new ColumnHeader { Tag = c.Item1, Width = c.Item2 });
            _fwLista.SelectedIndexChanged += (o, e) =>
            {
                if (_fwLista.SelectedItems.Count == 0) return;
                _remoto = _fwLista.SelectedItems[0].Tag as FirmwareRemoto;
                _local = null;
                MostrarElegido();
            };
            internet.Controls.AddRange(new Control[] { _fwBuscar, _fwInternet, _fwLista });

            _fwAbrir.SetBounds(16, 230, 150, 26);
            _fwAbrir.Click += (o, e) => AbrirFichero();
            var nota = new Label { Tag = "fw.notaNombre", ForeColor = SystemColors.GrayText };
            nota.SetBounds(174, 228, 292, 32);

            _fwElegido.SetBounds(10, 266, 456, 34);
            _fwGrabar.SetBounds(10, 304, 150, 28);
            _fwGrabar.Click += async (o, e) => await Grabar();
            _fwProgreso.SetBounds(170, 307, 296, 22);
            _fwEstado.SetBounds(10, 338, 456, 44);

            _tabFirmware.Controls.AddRange(new Control[] {
                _fwEquipo, internet, _fwAbrir, nota, _fwElegido, _fwGrabar, _fwProgreso, _fwEstado });

            _appNueva.LinkClicked += (o, e) =>
            {
                try { Process.Start(_app.Url); } catch (Exception ex) { _estado.Text = ex.Message; }
            };
        }

        /// <summary>Al conectar: qué lleva el equipo y si hay algo más nuevo.</summary>
        private void FirmwareConectado()
        {
            MostrarEquipo();
            if (_catalogo == null) ConsultarCatalogo(false);
            else Evaluar();
        }

        private void MostrarEquipo()
        {
            if (!_conectado)
            {
                _fwEquipo.Text = Textos.Get("fw.sinConexion");
                _fwEquipo.ForeColor = SystemColors.GrayText;
            }
            else if (!_link.Actualizable)
            {
                _fwEquipo.Text = Textos.Get("fw.sinSoporte");
                _fwEquipo.ForeColor = Color.Firebrick;
            }
            else
            {
                _fwEquipo.Text = string.Format(Textos.Get("fw.equipo"), _link.VersionFirmware, _link.Variante);
                _fwEquipo.ForeColor = SystemColors.ControlText;
            }
            Evaluar();
        }

        private void RetraducirFirmware()
        {
            // Textos.Aplicar no llega a las columnas: no son controles.
            foreach (ColumnHeader c in _fwLista.Columns) c.Text = Textos.Get((string)c.Tag);
            MostrarEquipo();
            MostrarElegido();
            RellenarLista();
            MostrarApp();
        }

        /// <summary>
        /// Al abrir y al conectar se consulta en silencio (sin red no se dice
        /// nada); con el botón, los errores sí se enseñan.
        /// </summary>
        private async void ConsultarCatalogo(bool aPeticion)
        {
            if (_consultando) return;
            _consultando = true;
            Habilitar();
            if (aPeticion) _fwInternet.Text = Textos.Get("fw.buscando");

            List<FirmwareRemoto> lista = null;
            AppRemota app = null;
            string error = null;
            try { lista = await Task.Run(() => Catalogo.Consultar(out app)); }
            catch (Exception ex) { error = ex.Message; }

            _consultando = false;
            if (IsDisposed) return;
            Habilitar();
            if (error != null)
            {
                if (aPeticion) _fwInternet.Text = string.Format(Textos.Get("fw.errServidor"), error);
                return;
            }

            _catalogo = lista;
            Version actual = Assembly.GetExecutingAssembly().GetName().Version;
            _app = app != null && app.Version > new Version(actual.Major, actual.Minor, actual.Build) ? app : null;
            MostrarApp();
            RellenarLista();
            Evaluar();
        }

        private void MostrarApp()
        {
            if (_app == null) return;
            _appNueva.Text = string.Format(Textos.Get("ventana.appNueva"), _app.Version);
            _appNueva.LinkArea = new LinkArea(0, _appNueva.Text.Length);
            _appNueva.Visible = true;
            _version.Visible = false;
        }

        private void RellenarLista()
        {
            _fwLista.Items.Clear();
            if (_catalogo == null) return;

            // Con el equipo identificado solo se ofrece su variante. La otra se
            // puede grabar a propósito abriéndola como fichero.
            string variante = _conectado && _link.Actualizable ? _link.Variante : null;
            foreach (FirmwareRemoto f in _catalogo)
            {
                if (variante != null && !string.Equals(f.Variante, variante, StringComparison.OrdinalIgnoreCase)) continue;
                string desc = f.Descripcion(Textos.Idioma);
                var item = new ListViewItem(new[] { f.Version.ToString(), f.Variante, f.Fecha, desc })
                {
                    Tag = f,
                    ToolTipText = desc
                };
                _fwLista.Items.Add(item);
                if (f == _remoto) item.Selected = true;
            }
            if (_remoto != null && _fwLista.SelectedItems.Count == 0)
            {
                _remoto = null;
                MostrarElegido();
            }
        }

        /// <summary>¿Hay algo más nuevo para este equipo? Lo dice en el título de la pestaña.</summary>
        private void Evaluar()
        {
            bool hay = false;
            if (_catalogo != null && _conectado && _link.Actualizable)
            {
                Version actual;
                Version.TryParse(_link.VersionFirmware, out actual);
                FirmwareRemoto nueva = Catalogo.MasNuevaPara(_catalogo, _link.Variante, actual);
                hay = nueva != null;
                if (hay)
                {
                    _fwInternet.Text = string.Format(Textos.Get("fw.hayNueva"), nueva.Version);
                    if (_remoto == null && _local == null)
                        foreach (ListViewItem item in _fwLista.Items)
                            if (item.Tag == nueva) item.Selected = true;
                }
                else
                {
                    _fwInternet.Text = Textos.Get("fw.alDia");
                }
            }
            else if (_catalogo != null)
            {
                _fwInternet.Text = string.Format(Textos.Get("fw.encontrados"), _catalogo.Count);
            }

            string clave = hay ? "tab.firmwareNuevo" : "tab.firmware";
            if ((string)_tabFirmware.Tag != clave)
            {
                _tabFirmware.Tag = clave;
                _tabFirmware.Text = Textos.Get(clave);
            }
        }

        private void AbrirFichero()
        {
            using (var dlg = new OpenFileDialog
            {
                Filter = "AstroK Panel firmware (astrokpanel_*.bin)|astrokpanel_*.bin|*.bin|*.bin",
                Title = Textos.Get("fw.abrir")
            })
            {
                if (dlg.ShowDialog(this) != DialogResult.OK) return;

                string clave;
                ImagenFirmware img;
                try { img = ImagenFirmware.Crear(Path.GetFileName(dlg.FileName), File.ReadAllBytes(dlg.FileName), out clave); }
                catch (Exception ex) { MostrarEstadoFw(ex.Message, true); return; }

                if (img == null)
                {
                    MessageBox.Show(this, Textos.Get(clave), Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }
                _local = img;
                _remoto = null;
                _fwLista.SelectedItems.Clear();
                MostrarElegido();
            }
        }

        private void MostrarElegido()
        {
            if (_local != null)
                _fwElegido.Text = string.Format(Textos.Get("fw.elegido"), _local.Nombre, _local.Version, _local.Variante,
                                                _local.Fecha.ToString("yyyy-MM-dd"));
            else if (_remoto != null)
                _fwElegido.Text = string.Format(Textos.Get("fw.elegido"), _remoto.Fichero, _remoto.Version,
                                                _remoto.Variante, _remoto.Fecha);
            else
                _fwElegido.Text = Textos.Get("fw.ningunoElegido");
            Habilitar();
        }

        private void MostrarEstadoFw(string texto, bool error)
        {
            _fwEstado.Text = texto;
            _fwEstado.ForeColor = error ? Color.Firebrick : SystemColors.ControlText;
        }

        private void HabilitarFirmware()
        {
            bool libre = !_grabando && !_ocupado;
            _fwBuscar.Enabled = libre && !_consultando;
            _fwAbrir.Enabled = _fwLista.Enabled = libre;
            _fwGrabar.Enabled = libre && _conectado && _link.Actualizable && _ultimo != null &&
                                !_ultimo.Moviendo && (_local != null || _remoto != null);
        }

        /// <summary>
        /// Descarga si hace falta, comprueba contra el equipo y graba. Otro chip
        /// se bloquea; otra variante o una versión que no es más nueva se pregunta.
        /// </summary>
        private async Task Grabar()
        {
            string puerto = PuertoElegido();
            ImagenFirmware img = _local;
            FirmwareRemoto remoto = _local == null ? _remoto : null;

            _grabando = true;
            _timer.Stop();
            _fwProgreso.Value = 0;
            Habilitar();
            try
            {
                if (remoto != null)
                {
                    MostrarEstadoFw(string.Format(Textos.Get("fw.descargando"), remoto.Fichero), false);
                    string clave = null;
                    try { img = await Task.Run(() => ImagenFirmware.Crear(remoto.Fichero, Catalogo.Descargar(remoto), out clave)); }
                    catch (Exception ex) { MostrarEstadoFw(string.Format(Textos.Get("fw.errDescarga"), ex.Message), true); return; }
                    if (img == null) { MostrarEstadoFw(Textos.Get(clave), true); return; }
                }

                if (img.ChipId != _link.ChipId)
                {
                    MostrarEstadoFw(string.Format(Textos.Get("fw.errChip"), img.ChipId, _link.ChipId), true);
                    return;
                }
                Version actual;
                Version.TryParse(_link.VersionFirmware, out actual);
                if (!string.Equals(img.Variante, _link.Variante, StringComparison.OrdinalIgnoreCase) &&
                    !Preguntar(string.Format(Textos.Get("fw.confirmarVariante"), img.Variante, _link.Variante), MessageBoxIcon.Warning))
                { MostrarEstadoFw("", false); return; }
                if (actual != null && img.Version <= actual &&
                    !Preguntar(string.Format(Textos.Get("fw.confirmarVersion"), img.Version, actual), MessageBoxIcon.Question))
                { MostrarEstadoFw("", false); return; }
                if (!Preguntar(string.Format(Textos.Get("fw.confirmar"), img.Nombre), MessageBoxIcon.Question))
                { MostrarEstadoFw("", false); return; }

                MostrarEstadoFw(string.Format(Textos.Get("fw.enviando"), 0), false);
                var avance = new Progress<int>(pct =>
                {
                    _fwProgreso.Value = pct;
                    MostrarEstadoFw(string.Format(Textos.Get("fw.enviando"), pct), false);
                });
                IProgress<int> informe = avance;
                int ultimo = -1;
                try
                {
                    await Task.Run(() => _link.ActualizarFirmware(img.Datos, (hecho, total) =>
                    {
                        int pct = (int)(100L * hecho / total);
                        if (pct != ultimo) informe.Report(ultimo = pct);
                    }));
                }
                catch (Exception ex)
                {
                    MostrarEstadoFw(string.Format(Textos.Get("fw.error"), ex.Message), true);
                    return;
                }

                // El equipo se reinicia con el firmware nuevo: se suelta el
                // puerto y se vuelve a conectar cuando conteste.
                MostrarEstadoFw(Textos.Get("fw.reiniciando"), false);
                _conectado = false;
                _ultimo = null;
                _calibracion = null;
                Retraducir();
                bool vuelto = await Task.Run(() => EsperarReinicio(puerto));
                if (IsDisposed) return;
                if (!vuelto)
                {
                    MostrarEstadoFw(Textos.Get("fw.hechoSinVersion"), true);
                    _estado.Text = "";
                    return;
                }

                // La web va detrás, con el programa nuevo ya arrancado: es el
                // que sabe recibirla (>WB...,W, desde 2.0).
                if (img.Web != null && _link.TieneRed)
                {
                    _fwProgreso.Value = 0;
                    MostrarEstadoFw(string.Format(Textos.Get("fw.enviandoWeb"), 0), false);
                    var avanceWeb = new Progress<int>(pct =>
                    {
                        _fwProgreso.Value = pct;
                        MostrarEstadoFw(string.Format(Textos.Get("fw.enviandoWeb"), pct), false);
                    });
                    IProgress<int> informeWeb = avanceWeb;
                    ultimo = -1;
                    try
                    {
                        await Task.Run(() => _link.ActualizarWeb(img.Web, (hecho, total) =>
                        {
                            int pct = (int)(100L * hecho / total);
                            if (pct != ultimo) informeWeb.Report(ultimo = pct);
                        }));
                    }
                    catch (Exception ex)
                    {
                        // El programa ya está grabado; solo falta la página.
                        MostrarEstadoFw(string.Format(Textos.Get("fw.errorWeb"), ex.Message), true);
                        _conectado = true;
                        _fallos = 0;
                        _estado.Text = string.Format(Textos.Get("panel.conectado"), puerto);
                        Retraducir();
                        _timer.Start();
                        return;
                    }

                    MostrarEstadoFw(Textos.Get("fw.reiniciando"), false);
                    vuelto = await Task.Run(() => EsperarReinicio(puerto));
                    if (IsDisposed) return;
                    if (!vuelto)
                    {
                        MostrarEstadoFw(Textos.Get("fw.hechoSinVersion"), true);
                        _estado.Text = "";
                        return;
                    }
                }

                _conectado = true;
                _fallos = 0;
                _local = null;
                _remoto = null;
                _estado.Text = string.Format(Textos.Get("panel.conectado"), puerto);
                MostrarEstadoFw(string.Format(Textos.Get("fw.hecho"), _link.VersionFirmware), false);
                Retraducir();
                RellenarLista();
                MostrarElegido();
                RedConectada();
                _timer.Start();
            }
            finally
            {
                _grabando = false;
                if (!IsDisposed) Habilitar();
            }
            await Sondear();
        }

        private bool EsperarReinicio(string puerto)
        {
            _link.Close();
            Thread.Sleep(3000);
            DateTime limite = DateTime.UtcNow.AddSeconds(40);
            while (DateTime.UtcNow < limite)
            {
                try
                {
                    _link.Open(puerto);
                    if (_link.Actualizable) return true;
                    _link.Close();
                }
                catch { }
                Thread.Sleep(1000);
            }
            return false;
        }

        private bool Preguntar(string texto, MessageBoxIcon icono)
        {
            return MessageBox.Show(this, texto, Text, MessageBoxButtons.YesNo, icono, MessageBoxDefaultButton.Button2) == DialogResult.Yes;
        }
    }
}
