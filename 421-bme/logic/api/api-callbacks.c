#include "api/api-commands.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "bme280-driver.h"
#include <inttypes.h>
#include "logic/logic.h"


static bool telemetry_needs_init = true;
static uint32_t period_ms = 0;
static uint64_t next_poll_us;

//static bme280_status_t status = 0;
static platform_bme_bus_t bus = {.address = 0x76};

static bme280_t sensor = {
    .interface = &bus,
    .read = platform_bme_read,
    .log = platform_bme_log,
    .write = platform_bme_write,
    .time_us = platform_time_us,

};


static bool read_decimal(const char *text, uint32_t max, uint32_t *value)
{
    if (*text == '+' || *text == '-')
        return false;

    char *end;
    errno = 0;
    unsigned long result = strtoul(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE || result > max)
        return false;

    *value = (uint32_t)result;
    return true;
}

static const char *status_name(bme280_status_t status)
{
    static const char *const names[] = {
        [BME280_OK] = "BME280_OK",
        [BME280_BAD_ARGUMENT] = "BME280_BAD_ARGUMENT",
        [BME280_IO_ERROR] = "BME280_IO_ERROR",
        [BME280_WRONG_DEVICE] = "BME280_WRONG_DEVICE",
        [BME280_TIMEOUT] = "BME280_TIMEOUT",
        [BME280_UNIMPLEMENTED] = "BME280_UNIMPLEMENTED",
        [BME280_NOT_INITIALIZED] = "BME280_NOT_INITIALIZED",
    };
    return names[status];
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

static bool read_byte(const char *text, uint8_t *byte)
{
    if (strlen(text) != 4 || text[0] != '0' || text[1] != 'x')
    {
        return false;
    }

    int high = hex_digit(text[2]);
    int low = hex_digit(text[3]);
    if (high < 0 || low < 0)
    {
        return false;
    }

    *byte = (uint8_t)(high * 16 + low);
    return true;
}







static void bme_init(const command_t *command)
{
    // без аргументов взять адрес из bus.address: после запуска там 0x76,
    // а после команды с явным адресом — последний сохранённый адрес
    // при одном аргументе разобрать его через read_byte() и проверить, что это 0x76 или 0x77
    // если аргументов больше одного, разбор не удался или указан другой адрес,
    // напечатать BME280_BAD_ARGUMENT и выйти
    // сохранить адрес в bus.address
    // вызвать bme280_init() и напечатать имя статуса

    platform_bme_bus_t *ptr = &bus;
    uint8_t  adressI2C = bus.address;
    

    if (command->argc > 1)
    {
        printf("BME280_BAD_ARGUMENT\n");
        return;
    }


    if (command->argc == 1)
    {
        if((!read_byte(command->argv[0], &adressI2C)) || (!((adressI2C == 0x76) || (adressI2C == 0x77))))
        {
        printf("BME280_BAD_ARGUMENT\n");
        return;
        }
      
    }

    ptr->address = adressI2C;
    bme280_status_t status = bme280_init(&sensor);

    telemetry_needs_init = status != BME280_OK;

    if((status == BME280_IO_ERROR) && (sensor.log != NULL))
    {

        //printf("Не удалось прочитать регистр ID\n");
        //puts(sensor.log);
    }
    printf("%s\n", status_name(status));
}





static void bme_id(const command_t *command)
{
    // без аргументов напечатать статус bme280_check_id(), иначе BME280_BAD_ARGUMENT

    if (command->argc)
    {
        printf("BME280_BAD_ARGUMENT\n");
        return;
    }

    bme280_status_t status = bme280_check_id(&sensor);
    printf("%s\n", status_name(status));
}




static void read_regs(const command_t *command)
{
    // разобрать номер регистра через read_byte(), число байтов length через read_decimal()
    // с пределом 256 - reg, нулевое число байтов не принимать

    uint8_t reg = 0;
    uint32_t length = 0;

    if (command->argc != 2 || !read_byte(command->argv[0], &reg) || !read_decimal(command->argv[1], (256 - reg), &length) || (length == 0))
    {
        printf("BME280_BAD_ARGUMENT\n");
        return;
    }

    // вызвать bme280_read_reg(&sensor, reg, buffer, length) и напечатать имя статуса без перевода строки
    // при BME280_OK напечатать каждый байт через " 0x%02X"
    uint8_t buffer[256];

    bme280_status_t status = bme280_read_reg(&sensor, reg, buffer, length);

    printf("%s", status_name(status));
    
    if(status == BME280_OK)
    {
        char msg[(length*5)+1];
        uint32_t bufLen = 0;    
        char hexString[6];

        for(uint8_t i = 0; i < length; i++)
        {
            sprintf(hexString, " 0x%02X",buffer[i]);
            msg[bufLen++] = hexString[0];
            msg[bufLen++] = hexString[1];
            msg[bufLen++] = hexString[2]; 
            msg[bufLen++] = hexString[3];
            msg[bufLen++] = hexString[4];
        }
        msg[bufLen] = '\0';
        puts(msg);
     }
    else
    {
        printf("\n");
    }

}



static void write_reg(const command_t *command)
{

    uint8_t reg = 0;
    uint8_t data = 0;

    if (command->argc != 2 || !read_byte(command->argv[0], &reg) || !read_byte(command->argv[1], &data))
    {
        printf("BME280_BAD_ARGUMENT\n");
        return;
    }

    
    bme280_status_t status = bme280_write_reg(&sensor, reg, data);
    printf("%s\n", status_name(status));


    // принять ровно два аргумента — номер регистра и значение
    // разобрать оба через read_byte(), при ошибке напечатать BME280_BAD_ARGUMENT и выйти
    // напечатать имя статуса bme280_write_reg()
}




static void bme_raw(const command_t *command)
{
    bme280_raw_t raw;

    if (command->argc != 0) 
    {
        printf("BME280_BAD_ARGUMENT\n");
        return;
    }

    bme280_status_t status = bme280_measure_raw(&sensor, &raw);

    // без аргументов вызвать bme280_measure_raw(), иначе BME280_BAD_ARGUMENT
    // напечатать имя статуса, при BME280_OK три отсчёта через пробел
    // в порядке температура, давление, влажность

    printf("%s", status_name(status));
    
    if(status == BME280_OK)
    {
      printf(" %u %u %u\n", (unsigned) raw.temperature, (unsigned) raw.pressure, (unsigned) raw.humidity);
     }
    else
    {
        printf("\n");
    }


}

static void print_sample(bme280_status_t status, const bme280_sample_t *sample)
{
    printf("%s", status_name(status));
    if (status == BME280_OK)
    {
        int32_t t = sample->temperature_centi_c;
        uint32_t magnitude = (uint32_t)(t < 0 ? -(int64_t)t : t);
        uint32_t h = sample->humidity_milli_pct;

        printf(" %s%" PRIu32 ".%02" PRIu32 " °C, %" PRIu32
               " Pa, %" PRIu32 ".%03" PRIu32 " %%RH",
               t < 0 ? "-" : "", magnitude / 100, magnitude % 100,
               sample->pressure_pa, h / 1000, h % 1000);
    }

    puts("");
}


static void measure(const command_t *command)
{
    bme280_sample_t sample;
    // без аргументов вызвать bme280_measure(), иначе BME280_BAD_ARGUMENT
    // напечатать результат через print_sample()

    bme280_status_t status = bme280_measure(&sensor, &sample);
    print_sample(status, &sample);
}

static void bme_tm(const command_t *command)
{
    uint32_t requested;
    
    if (command->argc != 1 || !read_decimal(command->argv[0],UINT32_MAX, &requested))
    {
        printf("BME280_BAD_ARGUMENT\n");
        return;
    }

    // разобрать один аргумент через read_decimal() с пределом UINT32_MAX
    // при ошибке напечатать BME280_BAD_ARGUMENT и оставить прежний период

    period_ms = requested;
    next_poll_us = platform_time_us(NULL) + (uint64_t)period_ms * 1000;
    puts("BME280_OK");
}

   
void logic_handle(void)
{
    // при нулевом периоде вернуться
    if(!period_ms) return;

    uint64_t now = platform_time_us(NULL);
    // если срок next_poll_us не наступил, вернуться
    if(now < next_poll_us) return;

    next_poll_us = now + (uint64_t)period_ms * 1000;
    // опросить датчик, как в шаге 3

    bme280_status_t status = BME280_OK;
    if (telemetry_needs_init)
        status = bme280_init(&sensor);

    bme280_sample_t sample;
    if (status == BME280_OK)
        status = bme280_measure(&sensor, &sample);

    telemetry_needs_init = status != BME280_OK;
    printf("TM ");
    print_sample(status, &sample);

}



const api_command_t api_commands[] = {
    {"bme_init", "[address]", bme_init},
    {"bme_id", "check chip ID", bme_id},
    {"read_regs", "<register> <count>", read_regs},
    {"write_reg", "<register> <value>", write_reg},
    {"bme_raw", "raw T, P and H", bme_raw},
    {"measure", "T, P and H", measure},
    {"bme_tm", "<period_ms>", bme_tm},
};

const uint32_t api_command_count = sizeof(api_commands) / sizeof(api_commands[0]);


