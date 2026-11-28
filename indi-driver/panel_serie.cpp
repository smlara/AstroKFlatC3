#include "panel_serie.h"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <thread>
#include <unistd.h>

PanelSerie::~PanelSerie()
{
    cerrar();
}

bool PanelSerie::abrir(const std::string &puerto, std::string &error)
{
    cerrar();
    int f = ::open(puerto.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (f < 0)
    {
        error = puerto + ": " + std::strerror(errno);
        return false;
    }

    // Un solo programa por equipo: en Windows lo garantiza el COM, aquí no.
    // Dos programas sobre el mismo puerto se roban las respuestas.
    if (::flock(f, LOCK_EX | LOCK_NB) != 0)
    {
        ::close(f);
        error = puerto + " is in use by another program";
        return false;
    }

    termios t {};
    if (::tcgetattr(f, &t) != 0)
    {
        ::close(f);
        error = puerto + ": not a serial port";
        return false;
    }
    ::cfmakeraw(&t);
    ::cfsetispeed(&t, B115200);
    ::cfsetospeed(&t, B115200);
    t.c_cflag |= CLOCAL | CREAD;
    ::tcsetattr(f, TCSANOW, &t);

    // ---- LO IMPORTANTE ----
    // El USB Serial/JTAG del C3 solo entrega datos con DTR asertado. Se
    // levantan DTR y RTS a la vez y no se tocan más: DTR solo con RTS bajo
    // arma el modo descarga y RTS solo reinicia el chip. Es lo que hace mal
    // el conector serie estándar de INDI, y por eso este driver abre el
    // puerto por su cuenta.
    int lineas = TIOCM_DTR | TIOCM_RTS;
    ::ioctl(f, TIOCMBIS, &lineas);

    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    ::tcflush(f, TCIFLUSH);

    fd = f;
    perdido = false;
    resto.clear();
    return true;
}

void PanelSerie::cerrar()
{
    if (fd >= 0)
        ::close(fd);
    fd = -1;
    resto.clear();
}

bool PanelSerie::escribir(const std::string &texto)
{
    if (fd < 0 || perdido)
        return false;

    size_t hecho = 0;
    while (hecho < texto.size())
    {
        ssize_t n = ::write(fd, texto.data() + hecho, texto.size() - hecho);
        if (n > 0)
        {
            hecho += (size_t)n;
            continue;
        }
        if (n < 0 && errno != EAGAIN && errno != EINTR)
        {
            perdido = true;
            return false;
        }
        pollfd pfd { fd, POLLOUT, 0 };
        if (::poll(&pfd, 1, 3000) <= 0)
            return false;
    }
    return true;
}

bool PanelSerie::leerLinea(std::string &linea, int timeoutMs)
{
    auto limite = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    for (;;)
    {
        size_t p = resto.find('\n');
        if (p != std::string::npos)
        {
            linea = resto.substr(0, p);
            resto.erase(0, p + 1);
            if (!linea.empty() && linea.back() == '\r')
                linea.pop_back();
            return true;
        }
        if (fd < 0 || perdido)
            return false;

        int quedan = (int)std::chrono::duration_cast<std::chrono::milliseconds>(
                         limite - std::chrono::steady_clock::now()).count();
        if (quedan <= 0)
            return false;

        pollfd pfd { fd, POLLIN, 0 };
        int r = ::poll(&pfd, 1, quedan);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            return false;
        // POLLHUP sin POLLIN: el USB se ha desenchufado.
        if (!(pfd.revents & POLLIN))
        {
            perdido = true;
            return false;
        }

        char buf[256];
        ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n < 0 && (errno == EAGAIN || errno == EINTR))
            continue;
        if (n <= 0)
        {
            perdido = true;
            return false;
        }
        resto.append(buf, (size_t)n);
    }
}

void PanelSerie::vaciar()
{
    resto.clear();
    if (fd < 0)
        return;
    char buf[256];
    pollfd pfd { fd, POLLIN, 0 };
    while (::poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN))
    {
        if (::read(fd, buf, sizeof(buf)) <= 0)
            break;
    }
}

bool PanelSerie::orden(const std::string &orden, std::string &respuesta, int timeoutMs)
{
    if (orden.empty())
        return false;
    vaciar();
    if (!escribir(">" + orden + "\n"))
        return false;

    std::string esperado = std::string("*") + orden[0];
    auto limite = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    for (;;)
    {
        int quedan = (int)std::chrono::duration_cast<std::chrono::milliseconds>(
                         limite - std::chrono::steady_clock::now()).count();
        std::string linea;
        if (quedan <= 0 || !leerLinea(linea, quedan))
            return false;
        // Líneas de arranque o respuestas atrasadas: se ignoran.
        if (linea.compare(0, esperado.size(), esperado) == 0)
        {
            respuesta = linea.substr(esperado.size());
            return true;
        }
    }
}
