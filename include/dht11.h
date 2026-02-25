#pragma once

struct Dht11Data {
    float temperature;
    float humidity;
    bool  valid;
};

class Dht11 {
public:
    explicit Dht11(int gpio_pin);
    Dht11Data read();
private:
    int _pin;
};
