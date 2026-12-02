#include "rgb_sensor.h"
#include "tm4c1294ncpdt.h"
#include <unistd.h>

#define COLOUR_DELAY   1000U  // Delay (ms) between R -> G and G -> B flashes
#define CAL_DELAY      5000U  // Delay (ms) before White and Black calibration captures
#define SYS_CLOCK_MHZ  16U    // Default 16 MHz PIOSC (change to 120U if PLL is set to 120 MHz)

#define AIN_PIN1       0U     // PE3 (Sensor 1)
#define AIN_PIN2       1U     // PE2 (Sensor 2)
#define AIN_PIN3       2U     // PE1 (Sensor 3)

static RgbReading latest;
static float rgb_voltages[3][3]; // [colour set][pin]
static float whiteCal[3][3];
static float blackCal[3][3];
static int times_read = 1;       // Number of samples per pin to average

static void PortN_Init(void){
	//Use PortN onboard LED	
	SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R12;				// activate clock for Port N
	while((SYSCTL_PRGPIO_R&SYSCTL_PRGPIO_R12) == 0){}	// allow time for clock to stabilize
	GPIO_PORTN_DIR_R |= 0x01;        								// make PN0 out (PN0 built-in LED1)
  GPIO_PORTN_AFSEL_R &= ~0x01U;     								// disable alt funct on PN0
  GPIO_PORTN_DEN_R |= 0x01;        								// enable digital I/O on PN0
																									// configure PN1 as GPIO
  //GPIO_PORTN_PCTL_R = (GPIO_PORTN_PCTL_R&0xFFFFFF0F)+0x00000000;
  GPIO_PORTN_AMSEL_R &= ~0x01U;     								// disable analog functionality on PN0		
	
	GPIO_PORTN_DATA_R ^= 0b00000001; 								//hello world!
	usleep(100000);														//.1s delay
	GPIO_PORTN_DATA_R ^= 0b00000001;	
	return;
}

static void flashLED(uint32_t delay){
    int i = 0;
	GPIO_PORTN_DATA_R ^= 0b00000001; 								//hello world!
	for (i = 0; i < delay ; i++) {
        usleep(10000);
    }													//.1s delay
	GPIO_PORTN_DATA_R ^= 0b00000001;
}


static float clamp_float(float val, float min_val, float max_val)
{
    if (val < min_val) {
        return min_val;
    }
    if (val > max_val) {
        return max_val;
    }
    return val;
}

static void read_rgb(int tally)
{
    const uint32_t pins[3] = {AIN_PIN1, AIN_PIN2, AIN_PIN3};

    if (tally <= 0) {
        return;
    }

    int i = 0;
    int j = 0;
    int k = 0;

    for (i = 0; i < 3; i++) { // per set
        for (j = 0; j < 3; j++) { // per pin
            float sum = 0.0f;

            for (k = 0; k < tally; k++) {
                ADC0_SSMUX3_R = pins[j];
                ADC0_PSSI_R |= 0x08U;
                while ((ADC0_RIS_R & 0x08U) == 0U) {}
                sum += ((float)ADC0_SSFIFO3_R * 3.3f) / 4095.0f;
                ADC0_ISC_R |= 0x08U;

                usleep(10000); // Wait 10 milli before reading again
            }
            rgb_voltages[i][j] = sum / (float)tally;
						
        }
				flashLED(20);

        // Waits between Red -> Green and Green -> Blue flashes
        if (i < 2) {
            usleep(120000);
        }
    }
}

void rgb_sensor_init(void)
{

        int i = 0;
        int j = 0;

		// PLL_Init();
		// SysTick_Init();
		PortN_Init();
    latest = (RgbReading){0};
    for ( i = 0; i < 3; i++) {
        for ( j = 0; j < 3; j++) {
            rgb_voltages[i][j] = 0.0f;
            whiteCal[i][j]     = 0.0f;
            blackCal[i][j]     = 0.0f;
        }
    }

    latest.r = 0U;
    latest.g = 0U;
    latest.b = 0U;
    latest.valid = false;

    // Clocks set for GPIO Port E and ADC0
    SYSCTL_RCGCGPIO_R |= 0x10U;
    SYSCTL_RCGCADC_R  |= 0x01U;
    while ((SYSCTL_PRGPIO_R & 0x10U) == 0U) {}
    while ((SYSCTL_PRADC_R  & 0x01U) == 0U) {}

    // PE1, PE2, PE3 as analog inputs (AIN2, AIN1, AIN0)
    GPIO_PORTE_DIR_R   &= ~0x0EU;
    GPIO_PORTE_AFSEL_R |=  0x0EU;
    GPIO_PORTE_DEN_R   &= ~0x0EU;
    GPIO_PORTE_AMSEL_R |=  0x0EU;

    // ADC configuration for sequencer 3, single sample, software trigger
    ADC0_ACTSS_R  &= ~0x08U;
    ADC0_EMUX_R   &= ~0xF000U;
    ADC0_SSEMUX3_R =  0U;
    ADC0_SSMUX3_R  =  AIN_PIN1;
    ADC0_SSCTL3_R  =  0x06U;
    ADC0_ISC_R     =  0x08U;
    ADC0_ACTSS_R  |=  0x08U;

    // First capture: WHITE calibration reference
	usleep(70000);
    for (i = 0; i < 1000 ; i++) {
        usleep(4970);
    }
    
    read_rgb(times_read);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            whiteCal[i][j] = rgb_voltages[i][j];
        }
    }

    // Second capture: BLACK calibration 
    usleep(8000);
    for (i = 0; i < 1000 ; i++) {
        usleep(3501);
    }
    read_rgb(times_read);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            blackCal[i][j] = rgb_voltages[i][j];
        }
    }
    for (i = 0; i < 500 ; i++) {
        usleep(3000);
    }
    for (i = 0; i < 500 ; i++) {
        usleep(3001);
    }
}

void rgb_sensor_poll(void)
{
    float normalized_rgb[3][3];
		
    read_rgb(times_read);

    int i = 0;
    int j = 0;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            float rawVal   = rgb_voltages[i][j];
            float greyDiff = whiteCal[i][j] - blackCal[i][j];

            if ((greyDiff > 0.0001f) || (greyDiff < -0.0001f)) {
                float scaled = ((rawVal - blackCal[i][j]) / greyDiff) * 255.0f;
                normalized_rgb[i][j] = clamp_float(scaled, 0.0f, 255.0f);
            } else {
                normalized_rgb[i][j] = 0.0f;
            }
        }
    }

    float r_avg = (normalized_rgb[0][0] + normalized_rgb[0][1] + normalized_rgb[0][2]) / 3.0f;
    float g_avg = (normalized_rgb[1][0] + normalized_rgb[1][1] + normalized_rgb[1][2]) / 3.0f;
    float b_avg = (normalized_rgb[2][0] + normalized_rgb[2][1] + normalized_rgb[2][2]) / 3.0f;

    latest.r = (uint8_t)(r_avg + 0.5f);
    latest.g = (uint8_t)(g_avg + 0.5f);
    latest.b = (uint8_t)(b_avg + 0.5f);
    latest.valid = true;
}

RgbReading rgb_sensor_get_latest(void)
{
    return latest;
}

