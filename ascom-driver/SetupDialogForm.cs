using System;
using System.Collections.Generic;
using System.Drawing;
using System.Reflection;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ASCOM.AstroK
{
    /// <summary>Elección del puerto COM del panel.</summary>
    public class SetupDialogForm : Form
    {
        private readonly ComboBox _puertos = new ComboBox();
        private readonly Button _buscar = new Button();
        private readonly Label _estado = new Label();
        private readonly ComboBox _idioma = new ComboBox();
        private readonly Button _aceptar = new Button();

        public string ComPort { get; private set; }

        public SetupDialogForm(string comPort)
        {
            ComPort = comPort;

            Tag = "ventana.titulo";
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 9F);
            ClientSize = new Size(420, 150);
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("ASCOM.AstroK.AstroKPanel.ico"))
            {
                if (s != null) Icon = new Icon(s);
            }

            var rotulo = new Label { Tag = "panel.puerto", Location = new Point(12, 19), Size = new Size(80, 20) };

            _puertos.SetBounds(95, 16, 210, 24);
            foreach (string p in BuscadorEquipos.TodosLosPuertos()) _puertos.Items.Add(p);
            _puertos.Text = comPort;

            _buscar.Tag = "panel.buscar";
            _buscar.SetBounds(315, 15, 93, 26);
            _buscar.Click += async (o, e) => await Buscar();

            _estado.SetBounds(12, 54, 396, 40);

            var rotuloIdioma = new Label { Tag = "ventana.idioma", Location = new Point(12, 115), Size = new Size(70, 20) };
            _idioma.DropDownStyle = ComboBoxStyle.DropDownList;
            _idioma.SetBounds(85, 111, 100, 24);
            foreach (string i in Textos.Idiomas) _idioma.Items.Add(Textos.NombreIdioma(i));
            _idioma.SelectedIndex = Array.IndexOf(Textos.Idiomas, Textos.Idioma);
            _idioma.SelectedIndexChanged += (o, e) =>
            {
                Textos.Cargar(Textos.Idiomas[_idioma.SelectedIndex]);
                _estado.Text = "";
                Textos.Aplicar(this);
            };

            _aceptar.Tag = "ventana.aceptar";
            _aceptar.SetBounds(220, 110, 90, 28);
            _aceptar.Click += (o, e) =>
            {
                ComPort = PuertoElegido();
                DialogResult = DialogResult.OK;
            };

            var cancelar = new Button { Tag = "ventana.cancelar", DialogResult = DialogResult.Cancel };
            cancelar.SetBounds(318, 110, 90, 28);

            Controls.AddRange(new Control[] { rotulo, _puertos, _buscar, _estado, rotuloIdioma, _idioma, _aceptar, cancelar });
            AcceptButton = _aceptar;
            CancelButton = cancelar;
            Textos.Aplicar(this);
        }

        private string PuertoElegido()
        {
            var panel = _puertos.SelectedItem as PanelEncontrado;
            return panel != null ? panel.Puerto : _puertos.Text.Trim().ToUpperInvariant();
        }

        private async Task Buscar()
        {
            _buscar.Enabled = _aceptar.Enabled = false;
            _estado.Text = Textos.Get("panel.buscando");

            List<PanelEncontrado> paneles = null;
            string error = null;
            try { paneles = await Task.Run(() => BuscadorEquipos.Buscar()); }
            catch (Exception ex) { error = ex.Message; }

            if (IsDisposed) return;
            _buscar.Enabled = _aceptar.Enabled = true;

            if (error != null)
            {
                _estado.Text = error;
            }
            else if (paneles.Count == 0)
            {
                _estado.Text = Textos.Get("panel.ninguno");
            }
            else
            {
                _puertos.Items.Clear();
                foreach (PanelEncontrado p in paneles) _puertos.Items.Add(p);
                _puertos.SelectedIndex = 0;
                _estado.Text = string.Format(Textos.Get("panel.encontrados"), paneles.Count);
            }
        }
    }
}
