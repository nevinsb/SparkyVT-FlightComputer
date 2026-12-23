//-----------------------------------------------
//Written by SparkyVT, TRA #12111, NAR #85720, L3
//-----------Change Log--------------------------
//22 OCT 23: Initial Build
//19 NOV 23: Added more devices
//----------------------------------
//This file is for the use of external libraries to drive devices & sensors not supported in Device_Drivers.ino, SX127X_Driver.ino, or UBLOX_GNSS_Config.ino
//This system can support exeternal libraries for 5 types of devices: 
//accelerometer, gyroscope, high-G accelerometer, barometric pressure/temperature, GNSS reciever, and packet radio
//To use external libraries follow the process below:
/*Step 1: Use the EEPROMsettings.txt file to identify which sensor(s) use an external library
Step 2: Find the function below for the sensor (i.e. accelerometer, gyroscope, magnetometer, etc)
Step 3: Follow the commented process and write the commands from the external library
Step 4: Place the EEPROMsettings.txt file in the root folder with the Settings.txt file (it will be deleted after use)*/

//Include statements
//#include <mySensor.h>
//#include <Adafruit_GPS.h>

//make necessary declarations
//Adafruit GPS setup
//Adafruit_GPS ultGPS(HWSERIAL);

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//Accelerometer
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

bool beginExternalAccel(){

  //write the begin statement to start the sensor
  bool accelResponse = false;
  //accelResponse = mySensorBegin();
  if(accelResponse){Serial.println("Acclerometer OK!");}
  else{Serial.println("Acclerometer not found!");}

  //set the range of the accelerometer to the maximum setting, usually 16Gs
  //setMySensorRange(16G);

  //tell the system the lsb per G from the data sheet
  float Sensor_G_per_LSB = 1;
  //Sensor_G_per_LSB = 0.000732;
  accel.gainX = accel.gainY = accel.gainZ = Sensor_G_per_LSB;

  //set the output data rate to at least 1000Hz
  //setMySensorODR();

  //tell the system how frequently to sample the sensor (this should be the ODR)
  uint32_t ODR = 1000;
  accel.timeBtwnSamp = (uint32_t)(1000000/ODR);

  //set the value where the system changes over to the high-G accelerometer
  //accel.ADCmax = percent threshold * maximum ADC output
  //percent threshould should be no less than 90%
  //maximum ADC output should be the maximum value the ADC can output, ie 12-bit ADC = 2048, 16-bit ADC = 32768
  accel.ADCmax = (int)(0.98 * 32768);

  return accelResponse;}

void getExternalAccel(){

  int16_t accelX, accelY, accelZ;
  accelX = accelY = accelZ = 0;

  //read the data, this must be the raw data for the system to work properly
  //getAccelData();

  //set the sensor raw data equal to the raw sensor output
  accel.rawX = accelX;
  accel.rawY = accelY;
  accel.rawZ = accelZ;}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//Gyroscope
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

bool beginExternalGyro(){

  //write the begin statement to start the sensor
  bool gyroResponse = false;
  //gyroResponse = mySensorBegin();

  //set the range of the gyro to maximum setting, usually 2000dps
  //setMySensorGain(2000DPS);

  //tell the system what the gain value is from the data sheet
  float degrees_per_LSB = 0.07;
  
  gyro.gainX = gyro.gainY = gyro.gainZ = degrees_per_LSB;

  //set the output data rate to at least 1000Hz
  //setMySensorODR();

  //tell the system how frequently to sample the sensor (this should be the ODR)
  uint32_t ODR = 1000;
  gyro.timeBtwnSamp = (uint32_t)(1000000/ODR);

  return gyroResponse;}

void getExternalGyro(){

  int16_t gyroX, gyroY, gyroZ;
  gyroX = gyroY = gyroZ = 0;

  //read the data, this must be the raw data for the system to work properly
  //getGyroData();
  
  //set the raw output values
  gyro.rawX = gyroX;
  gyro.rawY = gyroY;
  gyro.rawZ = gyroZ;}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//Magetometer
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

bool beginExternalMag(){

  //write the begin statement to start the sensor
  bool magResponse = false;
  //magResponse = mySensorBegin();
  if(magResponse){Serial.println("Magnetometer OK!");}
  else{Serial.println("Magnetometer not found!");}

  //set the range of the magnetometer to 4Gauss or 8 Gauss if the magnetic switch is enabled
  float gauss_per_LSB = 0.0;

  if(settings.magSwitchEnable){
    //setGain(8GAUSS);
    //gauss_per_LSB = 0.008;
  }
  else{
    //setGain(4GAUSS);
    //gauss_per_LSB = 0.004;
  }

  //tell the system what the gain value is from the data sheet
  mag.gainX = mag.gainY = mag.gainZ = gauss_per_LSB;

  //set the output data rate to at least 30Hz
  //setMySensorODR(30Hz);

  //tell the system how frequently to sample the sensor (this should be the ODR)
  uint32_t ODR = 30;
  mag.timeBtwnSamp = (uint32_t)(1000000/ODR);

  return magResponse;}

 void getExternalMag(){

  int16_t magX, magY, magZ;
  magX = magY = magZ = 0;

  //read the data, this must be the raw data for the system to work properly
  //getAccelData();
  
  //set the raw output values
  mag.rawX = magX;
  mag.rawY = magY;
  mag.rawZ = magZ;}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//High-G Accelerometer
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
bool beginExternalHighG(){

  //write the begin statement to start the sensor
  bool highG_Response = false;
  //highG_Response = mySensorBegin();
  if(highG_Response){Serial.println("High-G Acclerometer OK!");}
  else{Serial.println("High-G Acclerometer not found!");}

  //set the range of the accelerometer, usually to around 100Gs
  //setRange(100G);

  //tell the system the G's per LSB from the data sheet
  float Sensor_G_per_LSB = 0.0;
  //Sensor_G_per_LSB = 0.049;
  highG.gainX = highG.gainY = highG.gainZ = Sensor_G_per_LSB;

  //set the size of the moving average filter
  sizeHighGfilter = 15;

  //set the output data rate to at least 1000Hz
  //setODR(1000HZ);

  //tell the system how frequently to sample the sensor (this should be the ODR)
  uint32_t ODR = 1000;
  highG.timeBtwnSamp = (uint32_t)(1000000/ODR);

  return highG_Response;}

void getExternalHighG(){

  int16_t highG_X, highG_Y, highG_Z;
  highG_X = highG_Y = highG_Z = 0;

  //read the data, this must be the raw data for the system to work properly
  //getAccelData();
  
  //set the raw output values
  highG.rawX = highG_X;
  highG.rawY = highG_Y;
  highG.rawZ = highG_Z;}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//Barometric Pressure Sensor
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

bool beginExternalBaro(){

  //write the begin statement to start the sensor
  bool baroResponse = false;
  //baroResponse = mySensorBegin();
  if(baroResponse){Serial.println("Barometer OK!");}
  else{Serial.println("Barometer not found!");}

  //set the barometer precision to the maximum precision capable of at least 30Hz ODR
  //setRange(UltraHighPrecision);

  //set the output data rate to at least 30Hz
  //setODR(30HZ);

  //tell the system how frequently to sample the sensor (this should be the ODR)
  uint32_t ODR = 30;
  baro.timeBtwnSamp = (uint32_t)(1000000/ODR);

  return baroResponse;
}

void getExternalBaro(){

  //get a pressure reading, output must be in hPa
  //baro.pressure = getBaroData();

  //convert pressure to altitude
  //baro.rawAlt = convert(baro.pressure);

  //get a temperature reading, output must be in Celcius with 0.1C precision
  //baro.temperature = getTempData();

}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//GNSS Device
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
void externalGNSS_PSM(){

  //Set lower update rate for Adafruit Ultimate GPS
  //ultGPS.sendCommand(PMTK_SET_NMEA_UPDATE_100_MILLIHERTZ);
  }

void ExternalGNSSconfig(){

    //setup for the Adafruit Ultimate GPS

    //restrict the output sentences
    //ultGPS.sendCommand(PMTK_SET_NMEA_OUTPUT_RMCGGA);

    //increase the update rate
    //ultGPS.sendCommand(PMTK_SET_NMEA_UPDATE_10HZ);

    //increase the baud rate
    //ultGPS.sendCommand(PMTK_SET_BAUD_57600);
      
    //restart Serial output at a higher rate
    //Serial.begin(57600);
    }

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//Packet radio: Semtech SX1262 LoRa  (radio = 3 in the EEPROM settings)
//The radio code is in Sx1262Radio.cpp / .h with Semtech's sx126x_driver 2.5.0 files (sx126x.c, sx126x.h, ...)
//Modules: DX-LR30-900M22S, Waveshare Core1262-HF, EBYTE E22-900M22S
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//EEPROMsettings.txt:  radio = 3,  radio bus = S0,  radioCS = NSS pin,  radioIRQ = DIO1 pin,  radioRST = NRST pin
//BUSY, RXEN and TXEN have no entries in the EEPROM file, so they are set here.
#include "Sx1262Radio.h"

#define SX1262_BUSY_PIN   29
#define SX1262_RXEN_PIN   30
#define SX1262_TXEN_PIN   31

//called from the DIO1 interrupt when the packet has finished transmitting, lets the main loop send the next packet
void sx1262TxDone(){
  TX = false;}

bool beginExternalRadio(){

  //keep the starting power at or below the setting
  bool ok = sx1262Init(pins.radioCS, pins.radioRST, SX1262_BUSY_PIN, pins.radioIRQ, SX1262_RXEN_PIN, SX1262_TXEN_PIN,
                       settings.TXfreq, settings.TXpwr, sx1262TxDone);
  if(!ok){return false;}

  //set the packet timing, default for inflight data is 5 packets per second, 4 samples per packet
  //be very careful with these settings. If the packets are very large and the radio cannot transmit the data
  //before the next packet finishes, then the telemetry may not finish or the system may crash
  //SF7 / 125kHz airtime is about 150ms for a 62 byte packet
  pktInterval.preLiftoff = 1000000UL;//1 packet per second before liftoff
  pktInterval.inflight = 1000000UL;//1 packet per second while in flight (4 samples per packet)
  pktInterval.postFlight = 10000000UL;//10 seconds between packets post-flight
  pktInterval.samplesPerPkt = 4;
  TX = false;
  return true;}

bool setExternalRadioFreq(float freq){

  return sx1262SetFrequency(freq);}

bool setExternalRadioPwr(int8_t pwr){

  return sx1262SetPower(pwr);}

bool sendExternalRadioDataPkt(uint8_t* data, uint8_t len){

  radioFnctn = TXmode;
  //non-blocking send, the DIO1 interrupt clears the TX flag when the packet is finished
  bool ok = sx1262Send(data, len);
  if(!ok){TX = false;}
  return ok;}

void externalRadioSleep(){

  sx1262Sleep();
  radioFnctn = SleepMode;
  TX = false;}
