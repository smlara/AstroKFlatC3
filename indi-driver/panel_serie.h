#pragma once

#include <string>

/// Puerto USB del panel (USB Serial/JTAG del ESP32-C3) y el intercambio
/// orden/respuesta del protocolo Alnitak: ">X...\n" -> "*X...\n".
class PanelSerie
{
    public:
        ~PanelSerie();

        /// Abre el puerto. false y el motivo en 'error' si no se puede.
        bool abrir(const std::string &puerto, std::string &error);
        void cerrar();
        bool abierto() const
        {
            return fd >= 0;
        }

        /// Manda ">orden\n" y espera la línea que empieza por "*<letra>",
        /// descartando restos de respuestas anteriores. 'respuesta' es lo que
        /// va detrás de "*<letra>". false si se agota el tiempo o el puerto
        /// se ha caído.
        bool orden(const std::string &orden, std::string &respuesta, int timeoutMs = 1500);

        /// El puerto ha desaparecido (USB desenchufado).
        bool caido() const
        {
            return perdido;
        }

    private:
        bool escribir(const std::string &texto);
        bool leerLinea(std::string &linea, int timeoutMs);
        void vaciar();

        int fd = -1;
        std::string resto;
        bool perdido = false;
};
