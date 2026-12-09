#include "ili9341/ili9341-bus.h"

void ili9341_bus_end(const ili9341_bus_t *bus)
{
    bus->cs->set(bus->cs->context, true);
}

bool ili9341_bus_write_data(const ili9341_bus_t *bus, const uint8_t *data, size_t size)
{
    return bus->spi->write(bus->spi->context, data, size) == size;
}

static bool begin_command(const ili9341_bus_t *bus, uint8_t command)
{
    bus->cs->set(bus->cs->context, false);
    bus->dc->set(bus->dc->context, false);
    if (ili9341_bus_write_data(bus, &command, 1))
        return true;

    ili9341_bus_end(bus);
    return false;
}

bool ili9341_bus_begin_write(const ili9341_bus_t *bus, uint8_t command)
{
    if (!begin_command(bus, command))
        return false;

    bus->dc->set(bus->dc->context, true);
    return true;
}

bool ili9341_bus_write_command(const ili9341_bus_t *bus, uint8_t command, const uint8_t *data, size_t size)
{

    if(!size || data == NULL)
    {
        if (!begin_command(bus, command)) return false;

        ili9341_bus_end(bus);
        return true;
    }
    else
    {
        if (!ili9341_bus_begin_write(bus, command)) return false;
        if (!ili9341_bus_write_data(bus, data, size)) return false;
        ili9341_bus_end(bus);
        return true;
    }


}

bool ili9341_bus_read_command(const ili9341_bus_t *bus, uint8_t command, uint8_t *buffer, size_t length)
{

    if (!begin_command(bus, command)) return false;

    bus->dc->set(bus->dc->context, true);

    size_t len = bus->spi->read(bus->spi->context, buffer, length);

    ili9341_bus_end(bus);

    if(len != length) return false;

    return true;

}
