using System;
using System.Collections.Generic;
using System.IO.Ports;
using System.Linq;
using System.Management;
using System.Threading.Tasks;

namespace ASCOM.AstroK
{
    /// <summary>Un panel encontrado en un puerto.</summary>
    public sealed class PanelEncontrado
    {
        public string Puerto;
        public bool Tapa;

        /// <summary>Lo que se ve en el desplegable.</summary>
        public override string ToString()
        {
            return Puerto + "  -  AstroK Panel" + (Tapa ? " + " + Textos.Get("panel.tapa") : "");
        }
    }

    /// <summary>
    /// Localiza paneles entre los puertos serie. Solo se sondean los USB de
    /// Espressif: abrir un puerto reinicia el equipo que haya detrás, y así no
    /// se molesta a otros. Un enfocador o rotador AstroK libre sí se reinicia,
    /// pero no contesta a >P y no se lista.
    /// </summary>
    public static class BuscadorEquipos
    {
        private const string UsbEspressif = "USB\\VID_303A&PID_1001";

        private static List<string> PuertosUsb()
        {
            var puertos = new List<string>();
            string consulta = "SELECT Name, PNPDeviceID FROM Win32_PnPEntity WHERE Name LIKE '%(COM%'";
            using (var busqueda = new ManagementObjectSearcher(consulta))
            {
                foreach (ManagementObject dispositivo in busqueda.Get())
                {
                    string id = Convert.ToString(dispositivo["PNPDeviceID"]);
                    if (id == null || !id.StartsWith(UsbEspressif, StringComparison.OrdinalIgnoreCase)) continue;

                    string puerto = ExtraerPuerto(Convert.ToString(dispositivo["Name"]));
                    if (puerto != null && !puertos.Contains(puerto)) puertos.Add(puerto);
                }
            }
            return puertos;
        }

        /// <summary>Todos los puertos serie, en orden natural (COM2 antes que COM10).</summary>
        public static string[] TodosLosPuertos()
        {
            return SerialPort.GetPortNames().Distinct().OrderBy(Numero).ToArray();
        }

        /// <summary>Sondea los puertos a la vez: cada uno puede tardar unos segundos.</summary>
        public static List<PanelEncontrado> Buscar()
        {
            var sondeos = PuertosUsb().Select(p => Task.Run(() => Sondear(p))).ToArray();
            return sondeos.Select(t => t.Result).Where(e => e != null).OrderBy(e => Numero(e.Puerto)).ToList();
        }

        /// <summary>null si no hay un panel o si el puerto está ocupado.</summary>
        private static PanelEncontrado Sondear(string puerto)
        {
            try
            {
                using (var link = new DeviceLink())
                {
                    link.Open(puerto);
                    return new PanelEncontrado { Puerto = puerto, Tapa = link.TieneTapa };
                }
            }
            catch
            {
                return null;
            }
        }

        /// <summary>"Dispositivo serie USB (COM7)" -&gt; "COM7".</summary>
        private static string ExtraerPuerto(string nombre)
        {
            int abre = nombre.LastIndexOf('(');
            int cierra = nombre.LastIndexOf(')');
            if (abre < 0 || cierra < abre) return null;

            string dentro = nombre.Substring(abre + 1, cierra - abre - 1).Trim();
            return dentro.StartsWith("COM", StringComparison.OrdinalIgnoreCase) ? dentro : null;
        }

        private static int Numero(string puerto)
        {
            int n;
            return int.TryParse(new string(puerto.Where(char.IsDigit).ToArray()), out n) ? n : int.MaxValue;
        }
    }
}
