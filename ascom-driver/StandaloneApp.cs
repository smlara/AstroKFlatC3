using System;
using System.Windows.Forms;

namespace ASCOM.AstroK
{
    /// <summary>
    /// Aplicación independiente: la misma ventana que el driver, sin N.I.N.A. ni
    /// el selector de ASCOM. No necesita ASCOM Platform.
    ///
    /// El puerto puede pasarse como argumento; si no, busca el panel ella sola.
    /// </summary>
    public static class StandaloneApp
    {
        [STAThread]
        public static void Main(string[] args)
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);

            try
            {
                Application.Run(new SetupDialogForm(args.Length > 0 ? args[0] : "", true));
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.ToString(), "AstroK Panel", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }
    }
}
