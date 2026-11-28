#include "astrok_panel.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <glob.h>
#include <memory>
#include <vector>

static std::unique_ptr<AstroKPanel> panel(new AstroKPanel());

static const char *TAB_CALIBRACION = "Cover calibration";

// Límites del pulso del servo en el firmware (SERVO_MIN_US / SERVO_MAX_US).
static constexpr int PULSO_MIN = 500;
static constexpr int PULSO_MAX = 2500;

AstroKPanel::AstroKPanel() : LightBoxInterface(this), DustCapInterface(this)
{
    setVersion(ASTROK_VERSION_MAYOR, ASTROK_VERSION_MENOR);
}

const char *AstroKPanel::getDefaultName()
{
    return "AstroK Panel";
}

bool AstroKPanel::initProperties()
{
    INDI::DefaultDevice::initProperties();
    const char *nombre = getDeviceName();

    // La conexión no usa Connection::Serial: abre el USB a mano (ver
    // PanelSerie::abrir). Mismo nombre de propiedad que el conector estándar
    // para que los clientes reconozcan el puerto.
    PuertoTP[0].fill("PORT", "Port", "/dev/ttyACM0");
    PuertoTP.fill(nombre, "DEVICE_PORT", "USB port", CONNECTION_TAB, IP_RW, 60, IPS_IDLE);
    BuscarSP[0].fill("SEARCH", "Search", ISS_OFF);
    BuscarSP.fill(nombre, "ASTROK_USB_SEARCH", "Find on USB", CONNECTION_TAB, IP_RW, ISR_ATMOST1, 60, IPS_IDLE);

    EstadoTP[TAPA].fill("COVER", "Cover", "");
    EstadoTP[LUZ].fill("LIGHT", "Light", "");
    EstadoTP[MOTOR].fill("MOTOR", "Motor", "");
    EstadoTP.fill(nombre, "ASTROK_STATUS", "Status", MAIN_CONTROL_TAB, IP_RO, 60, IPS_IDLE);

    InfoTP[FIRMWARE].fill("FIRMWARE", "Firmware", "");
    InfoTP[VARIANTE].fill("VARIANT", "Variant", "");
    InfoTP.fill(nombre, "ASTROK_INFO", "Device", INFO_TAB, IP_RO, 60, IPS_IDLE);

    CalibracionNP[ACTUAL].fill("CURRENT", "Current (µs)", "%.0f", 0, PULSO_MAX, 1, 0);
    CalibracionNP[CERRADA].fill("CLOSED", "Closed (µs)", "%.0f", 0, PULSO_MAX, 1, 0);
    CalibracionNP[ABIERTA].fill("OPEN", "Open (µs)", "%.0f", 0, PULSO_MAX, 1, 0);
    CalibracionNP.fill(nombre, "ASTROK_SERVO", "Servo", TAB_CALIBRACION, IP_RO, 60, IPS_IDLE);
    MoverNP[0].fill("PULSE", "Pulse (µs)", "%.0f", PULSO_MIN, PULSO_MAX, 10, 1500);
    MoverNP.fill(nombre, "ASTROK_SERVO_MOVE", "Move to", TAB_CALIBRACION, IP_RW, 60, IPS_IDLE);
    GuardarSP[GUARDAR_CERRADA].fill("SAVE_CLOSED", "Save as closed", ISS_OFF);
    GuardarSP[GUARDAR_ABIERTA].fill("SAVE_OPEN", "Save as open", ISS_OFF);
    GuardarSP.fill(nombre, "ASTROK_SERVO_SAVE", "Save", TAB_CALIBRACION, IP_RW, ISR_ATMOST1, 60, IPS_IDLE);

    LI::initProperties(MAIN_CONTROL_TAB, CAN_DIM);
    DI::initProperties(MAIN_CONTROL_TAB, CAN_ABORT);

    // La tapa se añade al conectar, si el panel dice que la tiene (id 99).
    setDriverInterface(AUX_INTERFACE | LIGHTBOX_INTERFACE);
    addAuxControls();
    setDefaultPollingPeriod(1000);
    return true;
}

void AstroKPanel::ISGetProperties(const char *dev)
{
    INDI::DefaultDevice::ISGetProperties(dev);
    LI::ISGetProperties(dev);

    // Solo la primera vez: después DefaultDevice las manda a cada cliente.
    if (conexionDefinida)
        return;
    conexionDefinida = true;
    defineProperty(PuertoTP);
    defineProperty(BuscarSP);
    loadConfig(true, PuertoTP.getName());
}

bool AstroKPanel::updateProperties()
{
    INDI::DefaultDevice::updateProperties();

    if (isConnected())
    {
        defineProperty(EstadoTP);
        defineProperty(InfoTP);
        LI::updateProperties();
        if (tieneTapa)
        {
            DI::updateProperties();
            defineProperty(CalibracionNP);
            defineProperty(MoverNP);
            defineProperty(GuardarSP);
        }
    }
    else
    {
        deleteProperty(EstadoTP);
        deleteProperty(InfoTP);
        LI::updateProperties();
        if (tieneTapa)
        {
            DI::updateProperties();
            deleteProperty(CalibracionNP);
            deleteProperty(MoverNP);
            deleteProperty(GuardarSP);
        }
    }
    return true;
}

// =========================================================================
// Conexión
// =========================================================================

bool AstroKPanel::abrirYSaludar(const std::string &puerto, std::string &motivo)
{
    if (!serie.abrir(puerto, motivo))
        return false;

    // Si abrir el puerto ha reiniciado el panel, tarda unos segundos en
    // contestar: se insiste durante 6 s.
    std::string r;
    auto limite = std::chrono::steady_clock::now() + std::chrono::seconds(6);
    while (std::chrono::steady_clock::now() < limite)
    {
        if (serie.orden("P", r, 1000))
            break;
        r.clear();
        if (serie.caido())
            break;
    }
    if (r.size() < 2 || (r.compare(0, 2, "19") != 0 && r.compare(0, 2, "99") != 0))
    {
        serie.cerrar();
        motivo = "No AstroK Panel answered on " + puerto + ".";
        return false;
    }
    tieneTapa = r.compare(0, 2, "99") == 0;
    return true;
}

/// Puertos USB de Espressif (VID 303a). Solo se prueban esos: mandar órdenes
/// a una montura o a otro equipo cualquiera no es buena idea.
std::string AstroKPanel::buscarUsb()
{
    std::vector<std::string> candidatos;
    glob_t g {};
    if (::glob("/dev/serial/by-id/*", 0, nullptr, &g) == 0)
    {
        for (size_t i = 0; i < g.gl_pathc; i++)
        {
            std::string p = g.gl_pathv[i];
            if (p.find("Espressif") != std::string::npos || p.find("303a") != std::string::npos)
                candidatos.push_back(p);
        }
    }
    ::globfree(&g);

    if (serie.abierto())
        return "";

    for (const auto &p : candidatos)
    {
        std::string motivo;
        if (abrirYSaludar(p, motivo))
        {
            serie.cerrar();
            return p;
        }
    }
    return "";
}

bool AstroKPanel::Connect()
{
    fallosSeguidos = 0;
    estadoTapa = -1;
    tapaMoviendo = false;

    std::string puerto = PuertoTP[0].getText();
    std::string motivo;
    bool ok = abrirYSaludar(puerto, motivo);

    // Si el puerto guardado no vale (ha cambiado de ttyACM o es la primera
    // vez), se busca entre los de Espressif.
    if (!ok)
    {
        std::string otro = buscarUsb();
        if (!otro.empty() && otro != puerto)
        {
            LOGF_INFO("AstroK Panel found on %s", otro.c_str());
            PuertoTP[0].setText(otro);
            PuertoTP.apply();
            ok = abrirYSaludar(otro, motivo);
            if (ok)
                saveConfig(true, PuertoTP.getName());
        }
    }
    if (!ok)
    {
        LOG_ERROR(motivo.c_str());
        return false;
    }

    // >I: "<version>;<variante>;<chip>" tras el id. El firmware anterior a la
    // 1.0.0 no la tiene.
    std::string r;
    if (serie.orden("I", r) && r.size() > 2)
    {
        std::string resto = r.substr(2);
        size_t a = resto.find(';');
        size_t b = a == std::string::npos ? a : resto.find(';', a + 1);
        InfoTP[FIRMWARE].setText(resto.substr(0, a));
        InfoTP[VARIANTE].setText(a == std::string::npos ? "" : resto.substr(a + 1, b - a - 1));
    }
    else
    {
        InfoTP[FIRMWARE].setText("older than 1.0.0");
        InfoTP[VARIANTE].setText("");
    }

    setDriverInterface(AUX_INTERFACE | LIGHTBOX_INTERFACE | (tieneTapa ? DUSTCAP_INTERFACE : 0));
    syncDriverInfo();

    if (tieneTapa && serie.orden("Q", r))
        leerCalibracion(r);

    LOGF_INFO("Connected to the AstroK Panel on %s (%s cover), firmware %s.", PuertoTP[0].getText(),
              tieneTapa ? "with" : "without", InfoTP[FIRMWARE].getText());
    SetTimer(getCurrentPollingPeriod());
    return true;
}

bool AstroKPanel::Disconnect()
{
    serie.cerrar();
    return true;
}

void AstroKPanel::perderEquipo()
{
    LOG_ERROR("The AstroK Panel is not answering. Disconnected.");
    serie.cerrar();
    setConnected(false, IPS_ALERT);
    updateProperties();
}

// =========================================================================
// Sondeo
// =========================================================================

bool AstroKPanel::ordenNumero(const std::string &orden, int &valor)
{
    std::string r;
    if (!serie.orden(orden, r) || r.size() < 5)
        return false;
    valor = std::atoi(r.c_str() + 2);
    return true;
}

bool AstroKPanel::leerEstado()
{
    int s = 0, brillo = 0;
    if (!ordenNumero("S", s) || !ordenNumero("J", brillo))
        return false;

    bool mueve = (s / 100) % 10 == 1;
    bool luz = (s / 10) % 10 == 1;
    int tapa = s % 10;

    // Luz: se puede encender o apagar desde otro sitio, y el panel la apaga
    // solo al abrir la tapa.
    int indiceLuz = luz ? FLAT_LIGHT_ON : FLAT_LIGHT_OFF;
    if (LightSP.findOnSwitchIndex() != indiceLuz)
    {
        LightSP.reset();
        LightSP[indiceLuz].setState(ISS_ON);
        LightSP.setState(IPS_OK);
        LightSP.apply();
    }
    if ((int)LightIntensityNP[0].getValue() != brillo)
    {
        LightIntensityNP[0].setValue(brillo);
        LightIntensityNP.apply();
    }

    if (tieneTapa && (mueve != tapaMoviendo || tapa != estadoTapa))
    {
        if (mueve)
            ParkCapSP.setState(IPS_BUSY);
        else if (tapa == 1 || tapa == 2)
        {
            ParkCapSP.reset();
            ParkCapSP[tapa == 1 ? CAP_PARK : CAP_UNPARK].setState(ISS_ON);
            ParkCapSP.setState(IPS_OK);
            if (tapaMoviendo)
                LOG_INFO(tapa == 1 ? "Cover closed." : "Cover open.");
        }
        else if (tapa == 3)
        {
            ParkCapSP.reset();
            ParkCapSP.setState(IPS_ALERT);
            LOG_ERROR("The cover is not calibrated: set the closed and open positions in the Cover calibration tab.");
        }
        else
        {
            ParkCapSP.reset();
            ParkCapSP.setState(IPS_IDLE);
        }
        ParkCapSP.apply();
        tapaMoviendo = mueve;
        estadoTapa = tapa;
    }

    static const char *tapas[] = { "Unknown", "Closed", "Open", "Not calibrated" };
    std::string textoTapa = !tieneTapa ? "None" : mueve ? "Moving" : tapas[tapa < 4 ? tapa : 0];
    const char *textoLuz = luz ? "On" : "Off";
    const char *textoMotor = mueve ? "Running" : "Stopped";
    if (textoTapa != EstadoTP[TAPA].getText() || strcmp(textoLuz, EstadoTP[LUZ].getText()) != 0 ||
            strcmp(textoMotor, EstadoTP[MOTOR].getText()) != 0)
    {
        EstadoTP[TAPA].setText(textoTapa);
        EstadoTP[LUZ].setText(textoLuz);
        EstadoTP[MOTOR].setText(textoMotor);
        EstadoTP.setState(IPS_OK);
        EstadoTP.apply();
    }
    return true;
}

void AstroKPanel::TimerHit()
{
    if (!isConnected())
        return;

    if (leerEstado())
        fallosSeguidos = 0;
    else if (serie.caido() || ++fallosSeguidos >= 3)
    {
        perderEquipo();
        return;
    }
    SetTimer(getCurrentPollingPeriod());
}

// =========================================================================
// Caja de luz y tapa
// =========================================================================

bool AstroKPanel::EnableLightBox(bool enable)
{
    int v = 0;
    if (!ordenNumero(enable ? "L" : "D", v))
        return false;
    if (!enable)
        return true;

    // Con tapa, el panel solo enciende con ella cerrada y parada: contesta
    // igual, así que se comprueba en el estado.
    int s = 0;
    if (ordenNumero("S", s) && (s / 10) % 10 == 1)
        return true;
    LOG_ERROR("The light only turns on with the cover closed and stopped.");
    return false;
}

bool AstroKPanel::SetLightBoxBrightness(uint16_t value)
{
    char orden[8];
    snprintf(orden, sizeof(orden), "B%03u", (unsigned)(value > 255 ? 255 : value));
    int v = 0;
    return ordenNumero(orden, v);
}

IPState AstroKPanel::ParkCap()
{
    int v = 0;
    if (!tieneTapa || !ordenNumero("C", v))
        return IPS_ALERT;
    LOG_INFO("Closing the cover...");
    tapaMoviendo = true;
    return IPS_BUSY;
}

IPState AstroKPanel::UnParkCap()
{
    int v = 0;
    if (!tieneTapa || !ordenNumero("O", v))
        return IPS_ALERT;
    LOG_INFO("Opening the cover. The light turns off.");
    tapaMoviendo = true;
    return IPS_BUSY;
}

IPState AstroKPanel::AbortCap()
{
    int v = 0;
    if (!tieneTapa || !ordenNumero("H", v))
        return IPS_ALERT;
    LOG_WARN("Cover stopped. Its position is unknown until it is fully opened or closed.");
    tapaMoviendo = false;
    estadoTapa = 0;
    return IPS_OK;
}

// =========================================================================
// Calibración del servo
// =========================================================================

/// *Q99pulso,cerrada,abierta (µs; 0 = sin definir).
bool AstroKPanel::leerCalibracion(const std::string &respuesta)
{
    int actual = 0, cerrada = 0, abierta = 0;
    if (respuesta.size() < 3 || std::sscanf(respuesta.c_str() + 2, "%d,%d,%d", &actual, &cerrada, &abierta) != 3)
        return false;
    CalibracionNP[ACTUAL].setValue(actual);
    CalibracionNP[CERRADA].setValue(cerrada);
    CalibracionNP[ABIERTA].setValue(abierta);
    CalibracionNP.setState(IPS_OK);
    if (actual >= PULSO_MIN && actual <= PULSO_MAX)
        MoverNP[0].setValue(actual);
    return true;
}

// =========================================================================
// Propiedades
// =========================================================================

bool AstroKPanel::ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n)
{
    if (dev != nullptr && !strcmp(dev, getDeviceName()))
    {
        if (BuscarSP.isNameMatch(name))
        {
            BuscarSP.reset();
            if (isConnected())
            {
                LOG_WARN("Disconnect before searching.");
                BuscarSP.setState(IPS_ALERT);
            }
            else
            {
                std::string p = buscarUsb();
                if (p.empty())
                {
                    LOG_ERROR("No AstroK Panel found on USB.");
                    BuscarSP.setState(IPS_ALERT);
                }
                else
                {
                    LOGF_INFO("AstroK Panel found on %s", p.c_str());
                    PuertoTP[0].setText(p);
                    PuertoTP.apply();
                    saveConfig(true, PuertoTP.getName());
                    BuscarSP.setState(IPS_OK);
                }
            }
            BuscarSP.apply();
            return true;
        }

        if (GuardarSP.isNameMatch(name))
        {
            GuardarSP.update(states, names, n);
            int cual = GuardarSP.findOnSwitchIndex();
            GuardarSP.reset();
            std::string r;
            bool ok = cual >= 0 && serie.orden(cual == GUARDAR_CERRADA ? "Q1" : "Q2", r) && leerCalibracion(r);
            GuardarSP.setState(ok ? IPS_OK : IPS_ALERT);
            GuardarSP.apply();
            CalibracionNP.apply();
            if (ok)
            {
                LOGF_INFO("%s position saved in the panel: %.0f µs.", cual == GUARDAR_CERRADA ? "Closed" : "Open",
                          CalibracionNP[ACTUAL].getValue());
                // La tapa está ahora en esa posición.
                estadoTapa = -1;
            }
            return true;
        }

        if (DI::processSwitch(dev, name, states, names, n))
            return true;
        if (LI::processSwitch(dev, name, states, names, n))
            return true;
    }
    return INDI::DefaultDevice::ISNewSwitch(dev, name, states, names, n);
}

bool AstroKPanel::ISNewNumber(const char *dev, const char *name, double values[], char *names[], int n)
{
    if (dev != nullptr && !strcmp(dev, getDeviceName()))
    {
        if (MoverNP.isNameMatch(name))
        {
            MoverNP.update(values, names, n);
            char orden[16];
            snprintf(orden, sizeof(orden), "U%d", (int)MoverNP[0].getValue());
            std::string r;
            bool ok = serie.orden(orden, r) && leerCalibracion(r);
            MoverNP.setState(ok ? IPS_OK : IPS_ALERT);
            MoverNP.apply();
            CalibracionNP.apply();
            // Mover a mano deja la tapa en una posición que el panel no da
            // por abierta ni cerrada, y apaga la luz.
            estadoTapa = -1;
            return true;
        }
        if (LI::processNumber(dev, name, values, names, n))
            return true;
    }
    return INDI::DefaultDevice::ISNewNumber(dev, name, values, names, n);
}

bool AstroKPanel::ISNewText(const char *dev, const char *name, char *texts[], char *names[], int n)
{
    if (dev != nullptr && !strcmp(dev, getDeviceName()))
    {
        if (PuertoTP.isNameMatch(name))
        {
            PuertoTP.update(texts, names, n);
            PuertoTP.setState(IPS_OK);
            PuertoTP.apply();
            saveConfig(true, PuertoTP.getName());
            return true;
        }
        if (LI::processText(dev, name, texts, names, n))
            return true;
    }
    return INDI::DefaultDevice::ISNewText(dev, name, texts, names, n);
}

bool AstroKPanel::ISSnoopDevice(XMLEle *root)
{
    LI::snoop(root);
    return INDI::DefaultDevice::ISSnoopDevice(root);
}

bool AstroKPanel::saveConfigItems(FILE *fp)
{
    INDI::DefaultDevice::saveConfigItems(fp);
    PuertoTP.save(fp);
    return LI::saveConfigItems(fp);
}
