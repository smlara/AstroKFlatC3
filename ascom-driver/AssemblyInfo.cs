using System.Reflection;
using System.Runtime.InteropServices;

// DriverVersion de CoverCalibrator.cs va aparte: ASCOM lo define como "m.n".
[assembly: AssemblyTitle("AstroK Panel")]
[assembly: AssemblyDescription("ASCOM ICoverCalibratorV1 driver for the AstroK flat panel, over USB or Bluetooth")]
[assembly: AssemblyProduct("AstroK")]
[assembly: AssemblyVersion("2.0.0.0")]
[assembly: AssemblyFileVersion("2.0.0.0")]

// El registro COM lo hacen los atributos de la clase CoverCalibrator.
[assembly: ComVisible(false)]
