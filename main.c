/*
 * Laboratorio4.c
 *
 * Created: 13/04/2026 12:21:11 p. m.
 * Author : Angel21
 */ e


/*
 * Laboratorio 4 - PostLab COMPLETO
 * IE2023: Programacion de Microcontroladores
 *
 * SALIDAS:
 *   PD0-PD6  = Segmentos a-g del display (7 segmentos)
 *   PD7      = LED bit 0 del contador binario
 *   PB0-PB4  = LEDs bits 1-5 del contador binario
 *   PB5(D13) = LED de ALARMA (ADC > contador)
 *   PC0(A0)  = LED bit 6 del contador binario
 *   PC1(A1)  = LED bit 7 del contador binario
 *   PC4(A4)  = Transistor NPN display UNIDADES
 *   PC5(A5)  = Transistor NPN display DECENAS
 *
 * ENTRADAS:
 *   PC2(A2)  = Boton B1 (incrementar contador)
 *   PC3(A3)  = Boton B2 (decrementar contador)
 *   ADC7(A7) = Potenciometro
 */

#define F_CPU 16000000UL

#include <avr/io.h>
#include <util/delay.h>

//===== DEFINICIONES =====
#define BTN_INC   PC2   // Boton incrementar
#define BTN_DEC   PC3   // Boton decrementar
#define DISP_UNI  PC4   // Transistor display unidades
#define DISP_DEC  PC5   // Transistor display decenas
#define LED_ALARM PB5   // LED alarma en D13
#define DEBOUNCE  30    // Tiempo antirebote en ms

//===== TABLA 7 SEGMENTOS HEXADECIMAL (0-F) =====
// Catodo comun: 1 = segmento encendido
const unsigned char seg_table[16] = {
    0x3F, // 0
    0x06, // 1
    0x5B, // 2
    0x4F, // 3
    0x66, // 4
    0x6D, // 5
    0x7D, // 6
    0x07, // 7
    0x7F, // 8
    0x6F, // 9
    0x77, // A
    0x7C, // B
    0x39, // C
    0x5E, // D
    0x79, // E
    0x71  // F
};

//===== INICIALIZAR GPIO =====
void gpio_init(void)
{
    // Desactivar UART para liberar PD0 y PD1
    UCSR0B = 0x00;

    // PORTD: PD0-PD6 segmentos, PD7 LED bit0 contador
    DDRD  = 0xFF;
    PORTD = 0x00;

    // PORTB: PB0-PB4 LEDs contador, PB5 LED alarma
    DDRB |=  0x3F;      // PB0-PB5 como salidas
    PORTB &= ~0x3F;     // Apagar todo

    // PORTC:
    // PC0(A0), PC1(A1) -> salidas LEDs bit6 y bit7 contador
    // PC2(A2), PC3(A3) -> entradas con pull-up (botones)
    // PC4(A4), PC5(A5) -> salidas transistores displays
    DDRC  =  (1 << PC0) | (1 << PC1) |
             (1 << PC4) | (1 << PC5);          // Salidas
    DDRC &= ~((1 << PC2) | (1 << PC3));        // Entradas botones
    PORTC =   (1 << PC2) | (1 << PC3);         // Pull-up botones
}

//===== INICIALIZAR ADC =====
// Canal A7 (ADC7), referencia AVCC = 5V
void adc_init(void)
{
    // REFS0 = AVCC como referencia
    // MUX2+MUX1+MUX0 = canal 7 (A7)
    ADMUX  = (1 << REFS0) | (1 << MUX2) | (1 << MUX1) | (1 << MUX0);

    // ADEN = encender ADC
    // ADPS2:0 = prescaler 128 (16MHz/128 = 125kHz)
    ADCSRA = (1 << ADEN)  |
             (1 << ADPS2) |
             (1 << ADPS1) |
             (1 << ADPS0);
}

//===== LEER ADC ESTABLE =====
// Guarda el estado de todos los puertos
// Apaga TODO durante la lectura para eliminar ruido de LEDs
// Luego restaura el estado exacto anterior
unsigned int adc_leer(void)
{
    unsigned long suma = 0;

    // ---- Guardar estado actual de todos los puertos ----
    unsigned char portb_guardado = PORTB;
    unsigned char portc_guardado = PORTC;
    unsigned char portd_guardado = PORTD;

    // ---- Apagar TODO para lectura limpia ----
    PORTD &= ~0x7F;                              // Apagar segmentos PD0-PD6
    PORTD &= ~(1 << PD7);                        // Apagar LED bit0 contador
    PORTB &= ~0x3F;                              // Apagar LEDs PB0-PB5 y alarma
    PORTC &= ~((1 << PC0) | (1 << PC1) |        // Apagar LEDs bit6 y bit7
               (1 << PC4) | (1 << PC5));         // Apagar transistores displays

    // ---- Hacer 8 lecturas y promediar ----
    for (unsigned char i = 0; i < 8; i++)
    {
        ADCSRA |= (1 << ADSC);          // Iniciar conversion
        while (ADCSRA & (1 << ADSC));   // Esperar que termine
        suma += ADC;
    }

    // ---- Restaurar estado EXACTO anterior ----
    PORTB = portb_guardado;
    PORTC = portc_guardado;
    PORTD = portd_guardado;

    return (unsigned int)(suma / 8);
}

//===== ESCRIBIR SEGMENTOS EN EL DISPLAY =====
// Recibe un valor 0-15 y lo muestra en hexadecimal
void set_segments(unsigned char val)
{
    unsigned char seg = seg_table[val];

    // Limpiar segmentos anteriores (PD0-PD6)
    // Conservar PD7 (LED bit0 del contador)
    unsigned char estado_pd7 = PORTD & (1 << PD7);
    PORTD &= ~0x7F;

    // Mapeo fisico de segmentos a pines
    if (seg & 0x01) PORTD |= (1 << PD4); // segmento a
    if (seg & 0x02) PORTD |= (1 << PD3); // segmento b
    if (seg & 0x04) PORTD |= (1 << PD1); // segmento c
    if (seg & 0x08) PORTD |= (1 << PD0); // segmento d
    if (seg & 0x10) PORTD |= (1 << PD2); // segmento e
    if (seg & 0x20) PORTD |= (1 << PD5); // segmento f
    if (seg & 0x40) PORTD |= (1 << PD6); // segmento g

    // Restaurar PD7
    PORTD |= estado_pd7;
}

//===== REFRESCAR DISPLAYS (MULTIPLEXADO) =====
void display_refresh(unsigned char dec, unsigned char uni)
{
    // Mostrar digito DECENAS (display izquierdo)
    PORTC &= ~((1 << DISP_DEC) | (1 << DISP_UNI)); // Apagar ambos
    PORTC |=  (1 << DISP_DEC);                       // Encender decenas
    set_segments(dec);
    _delay_us(800);

    // Mostrar digito UNIDADES (display derecho)
    PORTC &= ~((1 << DISP_DEC) | (1 << DISP_UNI)); // Apagar ambos
    PORTC |=  (1 << DISP_UNI);                       // Encender unidades
    set_segments(uni);
    _delay_us(800);
}

//===== ESCRIBIR LEDS DEL CONTADOR BINARIO =====
void write_leds(unsigned char val)
{
    // Bit 0 -> PD7
    if (val & 0x01) PORTD |=  (1 << PD7);
    else            PORTD &= ~(1 << PD7);

    // Bits 1-5 -> PB0-PB4
    PORTB = (PORTB & ~0x1F) | ((val >> 1) & 0x1F);

    // Bit 6 -> PC0 (A0)
    if (val & (1 << 6)) PORTC |=  (1 << PC0);
    else                PORTC &= ~(1 << PC0);

    // Bit 7 -> PC1 (A1)
    if (val & (1 << 7)) PORTC |=  (1 << PC1);
    else                PORTC &= ~(1 << PC1);
}

//===== FUNCION ALARMA =====
// Escala ADC (0-1023) a 8 bits (0-255)
// Si ADC > contador -> encender LED alarma en D13
void check_alarm(unsigned int adc_val, unsigned char counter)
{
    unsigned char adc_8bit = (unsigned char)(adc_val >> 2);

    if (adc_8bit > counter)
        PORTB |=  (1 << LED_ALARM);  // Encender alarma
    else
        PORTB &= ~(1 << LED_ALARM);  // Apagar alarma
}

//===== PROGRAMA PRINCIPAL =====
int main(void)
{
    // Variables del contador binario
    unsigned char counter  = 0;
    unsigned char last_inc = 1;
    unsigned char last_dec = 1;
    unsigned char cur_inc  = 1;
    unsigned char cur_dec  = 1;

    // Variables del ADC y display
    unsigned int  adc_val = 0;
    unsigned char hex_dec = 0;   // Nibble alto (0-F)
    unsigned char hex_uni = 0;   // Nibble bajo (0-F)
    unsigned char adc_8bit = 0;  // ADC escalado a 8 bits

    // Inicializar perifericos
    gpio_init();
    adc_init();
    write_leds(counter);   // Mostrar 0 al inicio

    while (1)
    {
        // ===== REFRESCAR DISPLAYS =====
        // Se hace primero para que siempre este visible
        display_refresh(hex_dec, hex_uni);

        // ===== LEER BOTONES CON ANTIREBOTE =====
        cur_inc = PINC & (1 << BTN_INC);
        cur_dec = PINC & (1 << BTN_DEC);

        // Boton B1: INCREMENTAR (flanco de bajada)
        if (last_inc && !cur_inc)
        {
            _delay_ms(DEBOUNCE);
            cur_inc = PINC & (1 << BTN_INC);
            if (!cur_inc)
            {
                counter++;
                write_leds(counter);
            }
        }

        // Boton B2: DECREMENTAR (flanco de bajada)
        if (last_dec && !cur_dec)
        {
            _delay_ms(DEBOUNCE);
            cur_dec = PINC & (1 << BTN_DEC);
            if (!cur_dec)
            {
                counter--;
                write_leds(counter);
            }
        }

        last_inc = cur_inc;
        last_dec = cur_dec;

        // ===== LEER POTENCIOMETRO =====
        // Los LEDs no interfieren porque adc_leer()
        // guarda y restaura el estado de todos los puertos
        adc_val = adc_leer();

        // ===== CONVERTIR A DOS DIGITOS HEXADECIMALES =====
        // Escalamos de 10 bits (0-1023) a 8 bits (0-255)
        // para mostrar como "00" a "FF" en los displays
        adc_8bit = (unsigned char)(adc_val >> 2);
        hex_dec  = (adc_8bit >> 4) & 0x0F;  // Nibble alto
        hex_uni  =  adc_8bit       & 0x0F;  // Nibble bajo

        // ===== VERIFICAR ALARMA =====
        // Enciende D13 si ADC (8bits) > contador binario
        check_alarm(adc_val, counter);

    } // fin while

    return 0;
}


