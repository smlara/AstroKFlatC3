using System;
using System.Collections;
using System.Runtime.InteropServices;
using ASCOM;
using ASCOM.DeviceInterface;
using ASCOM.Utilities;

namespace ASCOM.AstroK
{
    /// <summary>
    /// Driver ASCOM del panel de flats AstroK, con o sin tapa.
    ///
    /// ICoverCalibratorV1 y no V2 para que valga también con ASCOM Platform 6.
    /// </summary>
    [Guid("b7f0c1d4-3a52-4e0b-8c6e-5d19f2a7e631")]
    [ProgId(DriverId)]
    [ClassInterface(ClassInterfaceType.None)]
    [ComVisible(true)]
    public class CoverCalibrator : ICoverCalibratorV1
    {
        internal const string DriverId = "ASCOM.AstroK.CoverCalibrator";
        private const string DriverDescriptionText = "AstroK Panel";
        private const string DeviceType = "CoverCalibrator";

        private const string ComPortProfileName = "COM Port";
        private const string ComPortDefault = "";

        private readonly DeviceLink _link = new DeviceLink();
        private bool _connected;
        private string _comPort;
        private TraceLogger _log;

        public CoverCalibrator()
        {
            _log = new TraceLogger("", "AstroKPanel");
            ReadProfile();
            _log.Enabled = true;
            _log.LogMessage("CoverCalibrator", "Driver started");
        }

        #region ICoverCalibratorV1

        public bool Connected
        {
            get { return _connected; }
            set
            {
                if (value == _connected) return;

                if (value)
                {
                    if (string.IsNullOrEmpty(_comPort))
                        throw new DriverException(Textos.Get("msg.sinPuerto"));
                    try
                    {
                        _link.Open(_comPort);
                    }
                    catch (Exception ex)
                    {
                        _log.LogMessage("Connected", ex.ToString());
                        throw new DriverException(_comPort + ": " + ex.Message, ex);
                    }
                    _connected = true;
                    _log.LogMessage("Connected", _comPort + ", cover: " + _link.TieneTapa +
                                                 ", extensions: " + _link.TieneExtensiones);
                }
                else
                {
                    _link.Close();
                    _connected = false;
                }
            }
        }

        // ---- Tapa ----

        public CoverStatus CoverState
        {
            get
            {
                Comprobar("CoverState");
                if (!_link.TieneTapa) return CoverStatus.NotPresent;

                EstadoPanel estado = Hablar("CoverState", () => _link.LeerEstado());
                if (estado.Moviendo) return CoverStatus.Moving;
                switch (estado.Tapa)
                {
                    case 1: return CoverStatus.Closed;
                    case 2: return CoverStatus.Open;
                    case 3: return CoverStatus.Error;
                    default: return CoverStatus.Unknown;
                }
            }
        }

        public void OpenCover()
        {
            ComprobarTapa("OpenCover");
            Ordenar("OpenCover", () => _link.AbrirTapa());
        }

        public void CloseCover()
        {
            ComprobarTapa("CloseCover");
            Ordenar("CloseCover", () => _link.CerrarTapa());
        }

        public void HaltCover()
        {
            ComprobarTapa("HaltCover");
            // Alnitak no tiene parada; >H es del firmware propio.
            if (!_link.TieneExtensiones) throw new MethodNotImplementedException("HaltCover");
            Ordenar("HaltCover", () => _link.PararTapa());
        }

        // ---- Luz ----

        public CalibratorStatus CalibratorState
        {
            get
            {
                Comprobar("CalibratorState");
                return Hablar("CalibratorState", () => _link.LeerEstado()).Luz
                    ? CalibratorStatus.Ready
                    : CalibratorStatus.Off;
            }
        }

        // ASCOM pide 0 con la luz apagada; el equipo conserva el brillo fijado.
        public int Brightness
        {
            get
            {
                Comprobar("Brightness");
                return Hablar("Brightness", () => _link.LeerEstado().Luz ? _link.LeerBrillo() : 0);
            }
        }

        public int MaxBrightness
        {
            get
            {
                Comprobar("MaxBrightness");
                return DeviceLink.BrilloMaximo;
            }
        }

        public void CalibratorOn(int brightness)
        {
            Comprobar("CalibratorOn");
            if (brightness < 0 || brightness > DeviceLink.BrilloMaximo)
                throw new InvalidValueException("CalibratorOn", brightness.ToString(),
                                                "0.." + DeviceLink.BrilloMaximo);

            // El brillo antes que la luz, para no dar un fogonazo con el anterior.
            bool encendida = Hablar("CalibratorOn", () =>
            {
                _link.FijarBrillo(brightness);
                _link.Encender();
                return _link.LeerEstado().Luz;
            });

            // Con la tapa sin cerrar el equipo no enciende, y no da error.
            if (!encendida)
                throw new ASCOM.InvalidOperationException(Textos.Get("msg.tapaNoCerrada"));
        }

        public void CalibratorOff()
        {
            Comprobar("CalibratorOff");
            Ordenar("CalibratorOff", () => _link.Apagar());
        }

        // ---- Comunes ----

        public string Description { get { return DriverDescriptionText; } }

        public string DriverInfo
        {
            get { return DriverDescriptionText + " - Alnitak protocol over USB CDC (DTR/RTS asserted) or Bluetooth LE"; }
        }

        // ASCOM define DriverVersion como "m.n": solo major y minor.
        public string DriverVersion { get { return "2.0"; } }

        public short InterfaceVersion { get { return 1; } }

        public string Name { get { return DriverDescriptionText; } }

        public ArrayList SupportedActions { get { return new ArrayList(); } }

        public string Action(string actionName, string actionParameters)
        {
            throw new ActionNotImplementedException(actionName);
        }

        public void CommandBlind(string command, bool raw)
        {
            throw new MethodNotImplementedException("CommandBlind");
        }

        public bool CommandBool(string command, bool raw)
        {
            throw new MethodNotImplementedException("CommandBool");
        }

        public string CommandString(string command, bool raw)
        {
            throw new MethodNotImplementedException("CommandString");
        }

        public void Dispose()
        {
            Connected = false;
            if (_log != null)
            {
                _log.Enabled = false;
                _log.Dispose();
                _log = null;
            }
        }

        public void SetupDialog()
        {
            if (_connected)
            {
                System.Windows.Forms.MessageBox.Show(Textos.Get("msg.desconectaAntes"));
                return;
            }

            using (var form = new SetupDialogForm(_comPort))
            {
                if (form.ShowDialog() == System.Windows.Forms.DialogResult.OK)
                {
                    _comPort = form.ComPort;
                    WriteProfile();
                }
            }
        }

        #endregion

        #region Comprobaciones

        private void Comprobar(string miembro)
        {
            if (!_connected) throw new NotConnectedException(miembro);
        }

        private void ComprobarTapa(string miembro)
        {
            Comprobar(miembro);
            if (!_link.TieneTapa) throw new MethodNotImplementedException(miembro);
        }

        // DeviceLink no lanza excepciones de ASCOM; se traducen aquí.
        private T Hablar<T>(string miembro, Func<T> accion)
        {
            try
            {
                return accion();
            }
            catch (Exception ex)
            {
                _log.LogMessage(miembro, ex.ToString());
                throw new DriverException(miembro + ": " + ex.Message, ex);
            }
        }

        private void Ordenar(string miembro, Action accion)
        {
            Hablar(miembro, () => { accion(); return true; });
        }

        #endregion

        #region Perfil ASCOM y registro COM

        private void ReadProfile()
        {
            // Sin registrar, Profile.GetValue() lanza y no debe tumbar el constructor.
            _comPort = ComPortDefault;
            try
            {
                using (var profile = new Profile { DeviceType = DeviceType })
                {
                    if (!profile.IsRegistered(DriverId)) return;
                    _comPort = profile.GetValue(DriverId, ComPortProfileName, string.Empty, ComPortDefault);
                }
            }
            catch (Exception ex)
            {
                _log.LogMessage("ReadProfile", "No profile, using defaults: " + ex.Message);
            }
        }

        private void WriteProfile()
        {
            using (var profile = new Profile { DeviceType = DeviceType })
            {
                profile.WriteValue(DriverId, ComPortProfileName, _comPort);
            }
        }

        [ComRegisterFunction]
        public static void RegisterASCOM(Type t)
        {
            using (var profile = new Profile { DeviceType = DeviceType })
            {
                profile.Register(DriverId, DriverDescriptionText);
            }
        }

        [ComUnregisterFunction]
        public static void UnregisterASCOM(Type t)
        {
            using (var profile = new Profile { DeviceType = DeviceType })
            {
                profile.Unregister(DriverId);
            }
        }

        #endregion
    }
}
