#include "keyboard.h"

#define BUTTON_START_STOP_IDX       (0)
#define BUTTON_LEFT_IDX             (1)
#define BUTTON_DOWN_IDX             (2)
#define BUTTON_UP_IDX               (3)
#define BUTTON_RIGHT_IDX            (4)
#define BUTTON_CENTER_IDX           (5)

struct button_t {
    GPIO_TypeDef* gpio_port;
    uint16_t      gpio_pin;
    bool          state;
    
    // For debounce
    uint32_t      timer;
    bool          last_state;
};
static button_t g_buttons[] = {
    { .gpio_port = GPIOE, .gpio_pin = GPIO_PIN_0, .state = true /* pull-up */, .timer = 0, .last_state = true }, // BUTTON_START_STOP
    { .gpio_port = GPIOE, .gpio_pin = GPIO_PIN_1, .state = true /* pull-up */, .timer = 0, .last_state = true }, // BUTTON_LEFT
    { .gpio_port = GPIOB, .gpio_pin = GPIO_PIN_7, .state = true /* pull-up */, .timer = 0, .last_state = true }, // BUTTON_DOWN
    { .gpio_port = GPIOB, .gpio_pin = GPIO_PIN_9, .state = true /* pull-up */, .timer = 0, .last_state = true }, // BUTTON_UP
    { .gpio_port = GPIOB, .gpio_pin = GPIO_PIN_8, .state = true /* pull-up */, .timer = 0, .last_state = true }, // BUTTON_RIGHT
    { .gpio_port = GPIOB, .gpio_pin = GPIO_PIN_6, .state = true /* pull-up */, .timer = 0, .last_state = true }, // BUTTON_CENTER
};

//
// static API
static void update_button_state(button_t* btn);


//
// external API
/// ***************************************************************************
/// @brief  Configure the active-low keyboard inputs with pull-ups
/// ***************************************************************************
void keyboard_init() {
    for (button_t& b : g_buttons) {
        GPIO_InitTypeDef gpio = {0};
        gpio.Pin   = b.gpio_pin;
        gpio.Mode  = GPIO_MODE_INPUT;
        gpio.Pull  = GPIO_PULLUP;
        gpio.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(b.gpio_port, &gpio);        
    }
}

/// ***************************************************************************
/// @brief  Poll all buttons and apply the debounce interval
/// @return Debounced button states, with true for a pressed button
/// ***************************************************************************
keyboard_state_t keyboard_process() {
    for (button_t& b : g_buttons) {
        update_button_state(&b);
    }
    return keyboard_state_t{
        .btn_start_stop = !g_buttons[BUTTON_START_STOP_IDX].state,
        .btn_left       = !g_buttons[BUTTON_LEFT_IDX].state,
        .btn_down       = !g_buttons[BUTTON_DOWN_IDX].state,
        .btn_center     = !g_buttons[BUTTON_CENTER_IDX].state,
        .btn_right      = !g_buttons[BUTTON_RIGHT_IDX].state,
        .btn_up         = !g_buttons[BUTTON_UP_IDX].state
    };
}



//
// static AP impl
/// ***************************************************************************
/// @brief  Accept a button level after it has been stable for more than 50 ms
/// @param  btn: non-null pointer to the button and its debounce state
/// ***************************************************************************
static void update_button_state(button_t* btn) {
    // Read GPIO state
    uint8_t gpio_state = HAL_GPIO_ReadPin(btn->gpio_port, btn->gpio_pin);

    // State changed?
    if (gpio_state != btn->last_state) {
        btn->timer = HAL_GetTick();
        btn->last_state = gpio_state;
    }

    // Stable state 50 ms?
    if (HAL_GetTick() - btn->timer > 50) {
        btn->state = gpio_state;
    }
}
