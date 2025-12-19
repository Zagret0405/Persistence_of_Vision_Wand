 
// Include standard libraries
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
// Include PICO libraries
#include "pico/stdlib.h"
#include "pico/multicore.h"
// Include hardware libraries
#include "hardware/pwm.h"
#include "hardware/irq.h"
#include "hardware/adc.h"
#include "hardware/pio.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "hardware/clocks.h"
// Include custom libraries
#include "tcp_server.h"
#include "mpu6050.h"
#include "pt_cornell_rp2040_v1_4.h"

// Include Project Libraries
#include "image_data.h"
#include "image_data2.h"
#include "image_data3.h"

// Arrays in which raw measurements will be stored
fix15 acceleration[3], gyro[3];
volatile fix15 valid_gyro;

// Some macros for max/min/abs
#define min(a,b) ((a<b) ? a:b)
#define max(a,b) ((a<b) ? b:a)
#define abs(a) ((a>0) ? a:-a)

// semaphore
static struct pt_sem vga_semaphore ;
volatile bool imu_needs_reset = false;
volatile int global_width[4] = {IMG_WIDTH,IMG_WIDTH2,IMG_WIDTH3,1};
volatile int img_index = 0;
// Some paramters for PWM
#define WRAPVAL 5000
#define CLKDIV  25.0
uint slice_num ;


#define IMU_PWR_PIN 14
#define buttonGPIO 15
#define SPI_PORT spi1
#define PIN_SCK 10          
#define PIN_TX 11    

#define SWING_THRESHOLD 125
#define PIXEL_STEP 0.1
#define NUM_LEDS 72
#define IMG_HEIGHT 72        
#define BRIGHTNESS 1 

#define TCP_IMGAE_WIDTH 168  //maximum ratio 21:9 image
#define TCP_IMGAE_HEIGHT 72


void apa102_start_frame() {
    uint8_t zeros[4] = {0, 0, 0, 0};
    spi_write_blocking(SPI_PORT, zeros, 4);
}

void apa102_end_frame() {
    uint8_t ones[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    spi_write_blocking(SPI_PORT, ones, 4);
}

void apa102_send_led(uint8_t r, uint8_t g, uint8_t b) {
    uint8_t frame[4];
    frame[0] = 224 + BRIGHTNESS;
    frame[1] = b;
    frame[2] = g;
    frame[3] = r;
    
    spi_write_blocking(SPI_PORT, frame, 4);
}

void led_show(int col_index) {
    apa102_start_frame();
    if(img_index == 0){
        for(int i=NUM_LEDS-1; i>=0; i--){
            apa102_send_led(image_r[i][col_index],image_g[i][col_index],image_b[i][col_index]);
        }
    }
    if(img_index == 1){
        for(int i=NUM_LEDS-1; i>=0; i--){
            apa102_send_led(image_r2[i][col_index],image_g2[i][col_index],image_b2[i][col_index]);
        }
    }
    if(img_index == 2){
        for(int i=NUM_LEDS-1; i>=0; i--){
            apa102_send_led(image_r3[i][col_index],image_g3[i][col_index],image_b3[i][col_index]);
        }
    }
    if(img_index == 3){
        for(int i=NUM_LEDS-1; i>=0; i--){
            apa102_send_led(tcp_image_r[i][col_index],tcp_image_g[i][col_index],tcp_image_b[i][col_index]);
        }
    }
    apa102_end_frame();
   
}

void led_off(){
    apa102_start_frame();
    for(int i=0; i< NUM_LEDS; i++){
        apa102_send_led(0,0,0);
    }

    apa102_end_frame();
}
// Interrupt service routine
void on_pwm_wrap() {

    // Clear the interrupt flag that brought us here
    pwm_clear_irq(pwm_gpio_to_slice_num(5));
    
    if(imu_needs_reset){
        PT_SEM_SIGNAL(pt, &vga_semaphore);
        return;
    }

    // Read the IMU, if it fails, recover
    if (mpu6050_read_raw(acceleration, gyro) != 0) {    //recover if read fails
        imu_needs_reset = true;
    } 
    else if(gyro[2]!= int2fix15(0)){
        valid_gyro = gyro[2];
    }
    PT_SEM_SIGNAL(pt, &vga_semaphore);
}

static PT_THREAD (protothread_display(struct pt *pt))
{
    // Indicate start of thread
    PT_BEGIN(pt) ;
    static int col_index = 0;
    static bool is_swing = false;
    static float swing_velocity = 0;
    static float swing_speed = 0;
    static float delta_angle = 0;
    static float angle = 0;
    while (true) {
        // Wait on semaphore
        PT_SEM_WAIT(pt, &vga_semaphore);
        swing_velocity = fix2float15(valid_gyro);
        swing_speed = abs(swing_velocity);
        
        if (swing_speed < SWING_THRESHOLD) {
            is_swing = false;
            led_off();
        }   
        else {
            if(!is_swing){
                is_swing = true;
                angle = 0;
                if(swing_velocity < 0) col_index = 0;
                else col_index = global_width[img_index] - 1;              //FIND THE DIRECTION
            }
            led_show(col_index); 
            delta_angle = swing_speed * 0.001;
            angle += delta_angle;
            if(angle >= PIXEL_STEP){
                angle -= PIXEL_STEP;

                //according to the direction
                if(swing_velocity < 0) col_index++;
                else col_index--;

            }
            if(col_index >= global_width[img_index]) {
                col_index = 0;
            }
            else if(col_index < 0){
                col_index = global_width[img_index] - 1;
            }
        }
        
    }
    // Indicate end of thread
    PT_END(pt);
}


static PT_THREAD (protothread_button(struct pt *pt))
{
    PT_BEGIN(pt) ;
    

    while(1) {
        PT_YIELD_UNTIL (pt,gpio_get(buttonGPIO)==1);

        PT_YIELD_usec (50000);  //50ms

        if(gpio_get(buttonGPIO)==1){ //button pressed
            if(img_index==3) img_index = 0;
            else img_index++;
        }

        PT_YIELD_UNTIL (pt,gpio_get(buttonGPIO)==0);

        PT_YIELD_usec (50000);  //50ms
      
    }
    PT_YIELD_usec(100000);
    PT_END(pt) ;
}

static PT_THREAD (protothread_recovery(struct pt *pt))
{
    PT_BEGIN(pt);

    while(1) {
        
        PT_YIELD_UNTIL(pt, imu_needs_reset == true);

        gpio_put(IMU_PWR_PIN, 0); 
        
        gpio_init(SDA_PIN); 
        gpio_set_dir(SDA_PIN, GPIO_OUT); 
        gpio_put(SDA_PIN, 0);

        gpio_init(SCL_PIN); 
        gpio_set_dir(SCL_PIN, GPIO_OUT); 
        gpio_put(SCL_PIN, 0);

        PT_YIELD_usec(10000); 
        gpio_put(IMU_PWR_PIN, 1);
        PT_YIELD_usec(30000); 

        i2c_init(I2C_CHAN, I2C_BAUD_RATE);
        gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
        gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);

        mpu6050_reset(); 

        PT_YIELD_usec(5000);
        imu_needs_reset = false;
    }
    PT_END(pt);
}
// Entry point for core 1
void core1_entry() {
    pt_add_thread(protothread_display) ;
    pt_schedule_start ;
}

int main() {

    // Overclock
    set_sys_clock_khz(125000, true) ;

    // Initialize stdio
    stdio_init_all();
    gpio_init(IMU_PWR_PIN);
    gpio_set_dir(IMU_PWR_PIN, GPIO_OUT);
    gpio_put(IMU_PWR_PIN, 1);

    sleep_ms(100);
    ////////////////////////////////////////////////////////////////////////
    ///////////////////////// SPI CONFIGURATION ////////////////////////////
    spi_init(SPI_PORT, 2000*1000);
    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_TX, GPIO_FUNC_SPI);
    
    ////////////////////////////////////////////////////////////////////////
    ///////////////////////// I2C CONFIGURATION ////////////////////////////
    i2c_init(I2C_CHAN, I2C_BAUD_RATE) ;
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C) ;
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C) ;

    // Pullup resistors on breakout board, don't need to turn on internals
    // gpio_pull_up(SDA_PIN) ;
    // gpio_pull_up(SCL_PIN) ;

    // MPU6050 initialization
    mpu6050_reset();
    mpu6050_read_raw(acceleration, gyro);

    ////////////////////////////////////////////////////////////////////////
    ///////////////////////// PWM CONFIGURATION ////////////////////////////
    ////////////////////////////////////////////////////////////////////////
    // Tell GPIO's 4,5 that they allocated to the PWM
    gpio_set_function(5, GPIO_FUNC_PWM);
    gpio_set_function(4, GPIO_FUNC_PWM);

    // Find out which PWM slice is connected to GPIO 5 (it's slice 2, same for 4)
    slice_num = pwm_gpio_to_slice_num(5);

    // Mask our slice's IRQ output into the PWM block's single interrupt line,
    // and register our interrupt handler
    pwm_clear_irq(slice_num);
    pwm_set_irq_enabled(slice_num, true);
    irq_set_exclusive_handler(PWM_IRQ_WRAP, on_pwm_wrap);
    irq_set_enabled(PWM_IRQ_WRAP, true);

    // This section configures the period of the PWM signals
    pwm_set_wrap(slice_num, WRAPVAL) ;
    pwm_set_clkdiv(slice_num, CLKDIV) ;

    // This sets duty cycle
    pwm_set_chan_level(slice_num, PWM_CHAN_B, 0);
    pwm_set_chan_level(slice_num, PWM_CHAN_A, 0);

    // Start the channel
    pwm_set_mask_enabled((1u << slice_num));

    // WIFI
    init_wifi_and_tcp_server();
    
    printf("hello\n");
    ////////////////////////////////////////////////////////////////////////
    ///////////////////////////// ROCK AND ROLL ////////////////////////////
    ////////////////////////////////////////////////////////////////////////
    // start core 1 
    multicore_reset_core1();
    multicore_launch_core1(core1_entry);

    // start core 0
    pt_add_thread(protothread_recovery) ;
    pt_add_thread(protothread_button);
    pt_schedule_start ;

}
