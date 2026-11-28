#pragma once

#include "panel_serie.h"

#include <defaultdevice.h>
#include <indidustcapinterface.h>
#include <indilightboxinterface.h>

/// Driver INDI del panel de flats AstroK avanzado: caja de luz regulable y,
/// si el jumper de la placa la activa, tapa con servo (DustCap).
///
/// Habla el protocolo Alnitak del firmware (">X\n" -> "*Xiiddd\n") más sus
/// extensiones: >H (parar la tapa), >U y >Q (calibrar el servo) e >I
/// (versión). El panel es la fuente de verdad: luz, brillo y tapa se leen de
/// él en cada sondeo, porque también se pueden cambiar desde otro sitio.
class AstroKPanel : public INDI::DefaultDevice, public INDI::LightBoxInterface, public INDI::DustCapInterface
{
    public:
        AstroKPanel();

        const char *getDefaultName() override;
        bool initProperties() override;
        void ISGetProperties(const char *dev) override;
        bool updateProperties() override;

        bool ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n) override;
        bool ISNewNumber(const char *dev, const char *name, double values[], char *names[], int n) override;
        bool ISNewText(const char *dev, const char *name, char *texts[], char *names[], int n) override;
        bool ISSnoopDevice(XMLEle *root) override;

    protected:
        bool Connect() override;
        bool Disconnect() override;
        void TimerHit() override;
        bool saveConfigItems(FILE *fp) override;

        // Caja de luz
        bool EnableLightBox(bool enable) override;
        bool SetLightBoxBrightness(uint16_t value) override;

        // Tapa
        IPState ParkCap() override;
        IPState UnParkCap() override;
        IPState AbortCap() override;

    private:
        bool abrirYSaludar(const std::string &puerto, std::string &motivo);
        std::string buscarUsb();
        bool leerEstado();
        bool leerCalibracion(const std::string &respuesta);
        void perderEquipo();

        /// Orden con la respuesta en número (los 3 dígitos tras el id).
        bool ordenNumero(const std::string &orden, int &valor);

        PanelSerie serie;
        bool tieneTapa = false;
        bool conexionDefinida = false;
        int fallosSeguidos = 0;
        int estadoTapa = -1;    // último dígito C de >S
        bool tapaMoviendo = false;

        // ---- Conexión ----
        INDI::PropertyText PuertoTP {1};
        INDI::PropertySwitch BuscarSP {1};

        // ---- Estado e información ----
        enum { TAPA, LUZ, MOTOR };
        INDI::PropertyText EstadoTP {3};
        enum { FIRMWARE, VARIANTE };
        INDI::PropertyText InfoTP {2};

        // ---- Calibración de la tapa ----
        enum { ACTUAL, CERRADA, ABIERTA };
        INDI::PropertyNumber CalibracionNP {3};
        INDI::PropertyNumber MoverNP {1};
        enum { GUARDAR_CERRADA, GUARDAR_ABIERTA };
        INDI::PropertySwitch GuardarSP {2};
};
