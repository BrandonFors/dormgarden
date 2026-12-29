# DormGarden

Dorms often aren't suitable places for many house plants. Dorms often lack significant lighting or space to place a houseplant by a window. Students are often busy and forget to properly monitor plants that require more attention. Students might leave for breaks and not be able to find someone able to water a more demanding plant for them.

This project aims to provide a minimally invasive solution that enables you to grow more demanding houseplants within your dorm. 

It will monitor soil moisture, temperature, and lighting. You will be able to configure when DormGarden should water your plant and when the grow lights should turn on/off. You can configure it to water your plant on a set schedule or detect when you've forgotten to water the plant so it can pick up your slack. Overall, it offers you a minimal solution to keeping many houseplants healthy within your dorm when conflicts arise from college life.

## gardenprobe_v2

### Description

gardenprobe is a wifi enabled capacitive soil moisture sensor. The circuitry includes an ESP32-C3 used for wifi and interfacing with the sensor, a LiPo battery charging and management circuit, and the sensor circuitry itself. To get a measurement, the MCU first has to send a 1MHz pwm wave with a 50% duty cycle through a low pass filter (LPF) created with a 10kOhm series resistor and the probe itself. The probe uses a copper pad attached to the LPF net and a surrounding ground pour. This allows the probe (capacitor) to change capacitance based on the surrounding material. In this case, wet or dry soil. The LPF output is then rectified using a schottky diode along with a capacitor and resistor attached to ground to get an output voltage. The output voltage is then read by an MCU adc channel.

The gardenprobe interfaces with a host computer over wifi which takes care for data storage. The firmware aims to maximize battery life while providing sufficient wifi redundancy so that measurement records are not dropped. ESPIDF wifi libraries are used to send http requests to the hosts after measurement(s) are taken. If a response is not received or wifi fails to connect, that measurement will be stored in a circular buffer so that it can attempt to be sent later.

When the garden probe is first powered on the user holds the probe in open air and then water to get the two extremes of our measurement scale. Measurements are then taken periodically and sent to the host over wifi. The ESP32-C3 then sleeps for a defined period, wakes up, reinitializes peripherals, and repeats the measurement process.


### Testing

I accidentally manufactured the Battery/USB power switching circuit with an NMOS instead of a PMOS (there was a 1 character difference in the name of the IC). So I had to replace each of the NMOSs with a PMOS.

gardenprobe is currently running for an extended period of time, but short term (3 days) functionality has already been verified and battery management is working properly.

### Resources
- https://wemakethings.net/2012/09/26/capacitance_measurement/ <- LPF description
- https://wyoextension.org/publications/html/B1331/
- https://github.com/RonMcKay/capacitive-soil-moisture-sensor
- https://www.electronics-tutorials.ws/rc/rc_1.html
