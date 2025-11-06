#include <Servo.h>
#include <Keypad.h>
#include <string.h>

const byte ROWS = 4;
const byte COLS = 4;

/* Pin layout for all the componenets */
Servo servo;
int echo = 2;
int trig = 3;
int green = 4;
int red = 5;
int buzzer = 6;
int servoPin = 7;
int temp = A1;

/* Constants in the code */
const int MAX_DISTANCE = 200;
const int MIN_DISTANCE = 50;
const char* personal_code = "2010#";
const int personal_code_len = 5;
const int CODE_TIMEOUT = 5; // in seconds
const int TEMP_THRESHOLD = 70;
const int DISTANCE_THRESHOLD = 10;

int EMERGENCY_FLAG = false;
int ENTERED_PERSONAL_CODE = false;
int EMERGENCY_START_TIME = -1000000;
int ENTERED_DISTANCE_FLAG = false;
int MOVED_OUT = false;

char keys[ROWS][COLS] =
{
  {'1','2','3', 'A'},
  {'4','5','6', 'B'},
  {'7','8','9', 'C'},
  {'*','0','#', 'D'}
};


byte rowPins[ROWS] = {29,28,27,26};
byte colPins[COLS] = {25,24,23,22};

Keypad customKeypad = Keypad(makeKeymap(keys), colPins, rowPins, ROWS, COLS);

/*Initialize Pins*/
void setup()
{
	Serial.begin(9600);
  	
  pinMode(red, OUTPUT);
  pinMode(green, OUTPUT);
  pinMode(trig, OUTPUT);
  pinMode(echo, INPUT);
  pinMode(buzzer, OUTPUT);
  servo.attach(servoPin);
  servo.write(-90);
}

/*User controlled variables*/
char input[personal_code_len + 1] = "";
int entered_distance = 0;
int index = 0;
char ck;

/*Program Controlled Variables*/
int currentAngle = 0;
int targetAngle = 180;
int direction = 1;
int distance = 0;

/*Variables to run Servo without using delay() function */
unsigned long currentMillis = millis();
unsigned long currentMillisP = millis();
unsigned long previousMillis = 0;
const unsigned long interval = 5; 
unsigned long previousMillisP = 0;


void loop(){
  /*Count milliseconds for servo to run*/
  currentMillis = millis();
  currentMillisP = currentMillis;
  RunServo();

  /*Get Key from keypad*/
  ck = customKeypad.getKey();

  /*Calculate Distance*/
  digitalWrite(trig, LOW); 
  delayMicroseconds(2);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);
  int duration = pulseIn(echo, HIGH, 10000); // third parameter is a timeout.
  distance = (duration*.0343)/2.0;
  if(distance < 1){ // Sensor times out and returns 0 sometimes
    return;
  }

  /*Check if distance is constant or if the operator moves*/
  if (ENTERED_DISTANCE_FLAG == true){
    if (!(entered_distance - distance > -DISTANCE_THRESHOLD && entered_distance - distance < DISTANCE_THRESHOLD) ){
      MOVED_OUT = true;
    }else{
      MOVED_OUT = false;
    }
  }

  if (ENTERED_DISTANCE_FLAG == false){ // first step, allow distance entry and check if valid.
    if (ck){
      if (ck == '#'){
        ValidateInitialDistance(entered_distance);
        return;
      }else{
        int dig = ck - '0';
        entered_distance = entered_distance * 10 + dig; // convert chars from keypad to int for distance.

        Serial.print("Entered Distance: ");
        Serial.println(entered_distance);
      }

    }
  }

  if (ENTERED_DISTANCE_FLAG == true && EMERGENCY_FLAG == false){ // second step, calculate temp and check if it reaches threadshold
    int temp_adc_val;
    float temp_val;
    temp_adc_val = analogRead(temp);	/* Read Temperature */
    temp_val = (temp_adc_val * (5.0/1024.0));	/* Convert adc value to equivalent voltage */
    temp_val = ((temp_val-0.5)*100);	/* LM35 gives output of 10mv/°C */

    Serial.print("Current Temp: ");
    Serial.println(temp_val);
    Serial.print("Current Distance: ");
    Serial.println(distance);
    if (temp_val > TEMP_THRESHOLD){ // if temp is beyond threshold then start emergency.
      StartEmergencyMode();
      Serial.println("Temperature too high! Entering emergency mode!");
    }
  }

  if (EMERGENCY_FLAG == true){ // Forth Step, allow personal code entry;
    if (EMERGENCY_START_TIME + CODE_TIMEOUT < (millis()/1000.0)){ // If Case for timeout
      resetID("Code Timeout Error");
      return;
    }
    if (MOVED_OUT == true){ // if case incase the operator moved too much from his entered position
      Serial.print("Entered Distance: ");
      Serial.print(entered_distance);
      Serial.print(", Current Distance: ");
      Serial.println(distance);
      resetID("Moved Out Error");
      return;
    }

    if (ck){ // personal code entry
      Serial.print("keypad: ");
      Serial.println(ck);
      input[index++] = ck;
      Serial.println(input);
    }
    
    if(!strcmp(input, personal_code)){ // verify if code was entered correctly
      EMERGENCY_FLAG = false;
      StopEmergency();
    }
  }
}

/*
  checks whether the distance of the operator is valid.
*/
void ValidateInitialDistance(int dist){
  if (dist >= MIN_DISTANCE && dist <= MAX_DISTANCE){
      Serial.print("Entered Valid Distance of: ");
      Serial.println(dist);
      ENTERED_DISTANCE_FLAG = true;
  }else{
    // pulse red led twice
    digitalWrite(red, HIGH);
    delay(100);
    digitalWrite(red, LOW);
    delay(100);
    digitalWrite(red, HIGH);
    delay(100);
    digitalWrite(red, LOW);

    entered_distance = 0;
    Serial.println("Distance invalid! enter range between 50 and 200 cm");
  }
}

/*
  Start Emergency mode, set all the flags and start timing
*/
void StartEmergencyMode(){
  Serial.println("Emergency Mode Started!");
  tone(buzzer, 600);

  EMERGENCY_START_TIME = millis()/1000.0;
  EMERGENCY_FLAG = true;
  digitalWrite(red, HIGH);
}

/*
  Force  reset of personal code entry.
*/
void resetID(char* str){
  digitalWrite(red, HIGH);
  delay(50);
  digitalWrite(red, LOW);
  delay(50);
  digitalWrite(red, HIGH);
  delay(50);
  digitalWrite(red, LOW);
  delay(50);
  digitalWrite(red, HIGH);

  for(int i = 0; i < personal_code_len+1; i++){ // clear input
      input[i] = '\0';
  }
  index = 0;

  EMERGENCY_START_TIME = millis()/1000.0;
  Serial.print(str); // print error
  Serial.println(" Try Again!");
}

/*
  Function to run servo, so we are not forced to use Delay() and block the system from running
*/
void RunServo(){
  if (EMERGENCY_FLAG == false){return;} // if it's not an emergency dont run

  if (currentMillis - previousMillis >= interval) { // check if enough time has passed to move the servo arm

    previousMillis = currentMillis; // update time

    // Update the servo position
    currentAngle += direction*2; // update angle 

    if (currentAngle >= 180 || currentAngle <= 0) {  // reverse direction if servo arm reaches either end
        direction = -direction; 
    }

    servo.write(currentAngle); // update servo arm angle
  }
}

/*Resets all flags, resets input, and turns green light for 10 seconds.*/
void StopEmergency(){

  EMERGENCY_FLAG = false;
  ENTERED_PERSONAL_CODE = false;
  EMERGENCY_START_TIME = -1000000;
  ENTERED_DISTANCE_FLAG = false;
  MOVED_OUT = false;
  entered_distance = 0;
  servo.write(-90);
  noTone(buzzer);
  for(int i = 0; i < personal_code_len+1; i++){ // clear input
    input[i] = '\0';
  }
  index = 0;
  digitalWrite(red, LOW);
  digitalWrite(green, HIGH);
  Serial.println("Emergency Stopped! System restart in 10 seconds.");
  delay(10000);
  digitalWrite(green, LOW);
}
