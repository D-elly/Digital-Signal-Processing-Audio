#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pico/time.h" // Para sleep_us

// --- Pinos de Debug ---
#define PINO_DEBUG_DIGITAL 4

// --- Pino Reset ---
#define PINO_FPGA_RESET 20u // Pino conectado ao reset do FPGA

// DEFINIÇÕES SPI e Pinos para o FPGA (Usando spi0 como no seu código)
#define SPI_FPGA_PORT spi0
#define PINO_SPI_SCK_FPGA 18u
#define PINO_SPI_MOSI_FPGA 19u
#define PINO_SPI_MISO_FPGA 16u // <<< HABILITADO
#define PINO_SPI_CS_FPGA  17u
#define SPI_BAUDRATE_HZ (2 * 1000 * 1000)  // a 2 mHz, mas o que?

// --- Taxa e Dados ---
#define SAMPLE_RATE_HZ 4000  //taxa de amostragem, vai impactar na forma de visualizar as ondas
#define DELAY_US (1000000 / SAMPLE_RATE_HZ)
const uint16_t palavras_spi[] = { 0xA5A5, 0xBEEF, 0xC0DE, 0x1234 };
const size_t num_palavras = sizeof(palavras_spi) / sizeof(palavras_spi[0]);

// --- Função para Resetar o FPGA ---
void reset_fpga() {
    printf("Resetando FPGA via GPIO %d...\n", PINO_FPGA_RESET);
    gpio_put(PINO_FPGA_RESET, 1); // Coloca FPGA em reset (assumindo ativo alto)
    sleep_ms(10);                 // Mantém em reset por 10ms
    gpio_put(PINO_FPGA_RESET, 0); // Libera o FPGA do reset
    printf("FPGA liberado do reset.\n");
    sleep_ms(1); // Pequeno delay para FPGA estabilizar
}

int main() {
    stdio_init_all();
    sleep_ms(5000); // Delay inicial
    printf("Iniciando SPI Master/Slave Test...\n");

    // --- Configuração Reset ---
    printf("Configurando pino de reset FPGA (GPIO %d) como saida\n", PINO_FPGA_RESET);
    gpio_init(PINO_FPGA_RESET);
    gpio_set_dir(PINO_FPGA_RESET, GPIO_OUT);
    // *** CORREÇÃO: Pulsa o reset ANTES de configurar o resto ***
    reset_fpga();

    // --- Configuração SPI0 ---
    printf("Configurando %s a %d Hz (SCK:%d, MOSI:%d, MISO:%d, CS:%d)\n",
           "SPI0", SPI_BAUDRATE_HZ, PINO_SPI_SCK_FPGA, PINO_SPI_MOSI_FPGA, PINO_SPI_MISO_FPGA, PINO_SPI_CS_FPGA);

    spi_init(SPI_FPGA_PORT, SPI_BAUDRATE_HZ);
    gpio_set_function(PINO_SPI_SCK_FPGA, GPIO_FUNC_SPI);
    gpio_set_function(PINO_SPI_MOSI_FPGA, GPIO_FUNC_SPI);
    gpio_set_function(PINO_SPI_MISO_FPGA, GPIO_FUNC_SPI); // <<< MISO Habilitado
    spi_set_format(SPI_FPGA_PORT, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    // --- Configuração CS ---
    gpio_init(PINO_SPI_CS_FPGA);
    gpio_set_dir(PINO_SPI_CS_FPGA, GPIO_OUT);
    gpio_put(PINO_SPI_CS_FPGA, 1); // CS começa inativo (alto)

    // --- Configuração Debug Digital ---
    printf("Configurando pino de debug FPGA (GPIO %d) como entrada\n", PINO_DEBUG_DIGITAL);
    gpio_init(PINO_DEBUG_DIGITAL);
    gpio_set_dir(PINO_DEBUG_DIGITAL, GPIO_IN);

    printf("Iniciando loop (Taxa: %d Hz, Delay: %d us)\n", SAMPLE_RATE_HZ, DELAY_US);
    uint current_word_index = 0;

    while (true) {
        uint16_t palavra_atual = palavras_spi[current_word_index];
        uint16_t dados_recebidos_miso = 0; // Para armazenar dados do MISO

        // --- Transmissão e Recepção SPI ---
        gpio_put(PINO_SPI_CS_FPGA, 0); // Ativa CS (Baixo)

        spi_write16_read16_blocking(SPI_FPGA_PORT, &palavra_atual, &dados_recebidos_miso, 1);

        // *** CORREÇÃO: Descomentado para desativar CS ***
        gpio_put(PINO_SPI_CS_FPGA, 1); // Desativa CS (Alto)

        // --- Impressão Atualizada ---
        printf("E:0x%04X R:", palavra_atual); // Enviado
        // Imprime os bits recebidos no MISO
        for (int i = 15; i >= 0; i--) {
            printf("%d", (dados_recebidos_miso >> i) & 1);
        }
        printf("(0x%04X) | Dbg:%d\n", dados_recebidos_miso, pin_digital);

        // --- Próxima Palavra e Delay ---
        current_word_index = (current_word_index + 1) % num_palavras;
        sleep_us(DELAY_US);
    }
    return 0;
}
