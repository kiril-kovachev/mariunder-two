/***************************************************
 * InertiaAssistant.cpp
 ****************************************************/

#include "InertiaAssistant.h"
#include "Face.h"

// Set to 1 to log inertia physics to Serial (noisy - slows the render loop)
#ifndef INERTIA_DEBUG
#define INERTIA_DEBUG 0
#endif

InertiaAssistant::InertiaAssistant(Face& face)
    : _face(face),
      _motionManager(nullptr),
      _velocityX(0),
      _velocityY(0),
      _positionX(0),
      _positionY(0),
      _lastGyroX(0),
      _lastGyroY(0),
      _lastGyroZ(0),
      _lastUpdateTime(0),
      _lastLoggedPositionMag(0) {}

void InertiaAssistant::SetMotionManager(MotionManager* motionManager) {
    _motionManager = motionManager;
}

void InertiaAssistant::Update() {
    if (!Enabled || _motionManager == nullptr) {
        return;
    }

    uint32_t currentTime = millis();

    // Initialize timing on first update
    if (_lastUpdateTime == 0) {
        _lastUpdateTime = currentTime;
        return;
    }

    // Calculate time delta in seconds
    float deltaTime = (currentTime - _lastUpdateTime) / 1000.0f;
    _lastUpdateTime = currentTime;

    // Clamp delta time to prevent large jumps
    if (deltaTime > 0.1f) deltaTime = 0.1f;

    // Gravity rest point: where the eyes settle given the current tilt
    float restX = 0.0f, restY = 0.0f;
    if (TiltGain != 0.0f) {
        float ax = _motionManager->getAngleX();
        float ay = _motionManager->getAngleY();
        if (!_tiltInit) {
            _refAngleX = ax;
            _refAngleY = ay;
            _tiltInit = true;
        }
        float dx = ax - _refAngleX, dy = ay - _refAngleY;
        while (dx > 180.0f) dx -= 360.0f;
        while (dx < -180.0f) dx += 360.0f;
        while (dy > 180.0f) dy -= 360.0f;
        while (dy < -180.0f) dy += 360.0f;
        // Let the reference creep towards the current tilt
        float k = deltaTime / TiltSettleSeconds;
        if (k > 1.0f) k = 1.0f;
        _refAngleX += dx * k;
        _refAngleY += dy * k;
        // Opposite sign to the rotation "lag" below: lag is the eyes staying put while the
        // head turns; gravity is them then rolling to the low side
        restX = constrain(dy * TiltGain, -MaxTilt, MaxTilt);
        restY = constrain(-dx * TiltGain, -MaxTilt, MaxTilt);
    }
    // Slide towards the tilt position (~0.5s), separately from the rotation physics
    float tk = deltaTime / 0.5f;
    if (tk > 1.0f) tk = 1.0f;
    _tiltX += (restX - _tiltX) * tk;
    _tiltY += (restY - _tiltY) * tk;

    // Determine if the device is actually moving using accelerometer-based logic
    bool isMoving = _motionManager->isMoving();

    // Get latest gyroscope data from MotionManager (degrees/second)
    float gyroDegX = _motionManager->getGyroX();
    float gyroDegY = _motionManager->getGyroY();

    if (!isMoving) {
        // Device is effectively still: only decay back towards center.
        _velocityX -= _positionX * ReturnSpeed;
        _velocityY -= _positionY * ReturnSpeed;

        _velocityX *= Damping;
        _velocityY *= Damping;

        _positionX += _velocityX * deltaTime;
        _positionY += _velocityY * deltaTime;
    } else {
        // Device is moving: use gyro data to drive inertia effect.
        float gyroMag = sqrt(gyroDegX * gyroDegX + gyroDegY * gyroDegY);

        if (gyroMag < 5.0f) {
            // Very small rotation: treat like decay-only step.
            _velocityX -= _positionX * ReturnSpeed;
            _velocityY -= _positionY * ReturnSpeed;

            _velocityX *= Damping;
            _velocityY *= Damping;

            _positionX += _velocityX * deltaTime;
            _positionY += _velocityY * deltaTime;
        } else {
            // Apply rotation data to create inertia effect (gyro already in deg/s — no rad conversion)
            float accelX = -gyroDegY * Sensitivity * 4.0f;  // Negate for natural feel
            float accelY =  gyroDegX * Sensitivity * 4.0f;

            // Update velocity with acceleration and damping
            _velocityX += accelX * deltaTime;
            _velocityY += accelY * deltaTime;

            _velocityX *= Damping;
            _velocityY *= Damping;

            // Add return force towards center (spring-like behavior)
            _velocityX -= _positionX * ReturnSpeed;
            _velocityY -= _positionY * ReturnSpeed;

            // Update position
            _positionX += _velocityX * deltaTime;
            _positionY += _velocityY * deltaTime;
        }

        // Clamp position to max displacement in all cases
        if (_positionX > MaxDisplacement) _positionX = MaxDisplacement;
        if (_positionX < -MaxDisplacement) _positionX = -MaxDisplacement;
        if (_positionY > MaxDisplacement) _positionY = MaxDisplacement;
        if (_positionY < -MaxDisplacement) _positionY = -MaxDisplacement;
    }

    // Calculate movement magnitude to determine if inertia effect is significant
    float positionMagnitude = sqrt(_positionX * _positionX + _positionY * _positionY);
    float velocityMagnitude = sqrt(_velocityX * _velocityX + _velocityY * _velocityY);
    const float LOG_THRESHOLD = 0.5f;  // Only log when movement is significant (0.5 pixels)

    // Apply to eyes via InertiaTransformation
    Transformation t;
    t.MoveX = _positionX + _tiltX;
    t.MoveY = _positionY + _tiltY;
    t.ScaleX = 1.0f;
    t.ScaleY = 1.0f;

    // Log when inertia effect changes significantly (every 1.0 pixel change in position magnitude)
    // This prevents spam while still providing useful debug information
#if INERTIA_DEBUG
    if ((positionMagnitude > LOG_THRESHOLD || velocityMagnitude > 0.1f) &&
        abs(positionMagnitude - _lastLoggedPositionMag) >= 1.0f) {
        Serial.print("[Inertia] Effect triggered - Pos: (");
        Serial.print(_positionX);
        Serial.print(", ");
        Serial.print(_positionY);
        Serial.print(") Vel: (");
        Serial.print(_velocityX);
        Serial.print(", ");
        Serial.print(_velocityY);
        Serial.print(") GyroDeg: (");
        Serial.print(gyroDegX);
        Serial.print(", ");
        Serial.print(gyroDegY);
        Serial.println(")");
        _lastLoggedPositionMag = positionMagnitude;
    }
#else
    (void)positionMagnitude; (void)velocityMagnitude; (void)LOG_THRESHOLD;
#endif

    // Directly apply the physics position to the transformation.
    // The physics simulation above already produces smooth, lag-based movement.
    // The previous SetDestin+Restart approach reset the animation to t=0 every frame,
    // which caused Eye::Update() to evaluate Current = Origin (old position) each time,
    // effectively freezing the eyes and preventing any visible inertia effect.
    _face.LeftEye.InertiaTransformation.Origin  = t;
    _face.LeftEye.InertiaTransformation.Destin  = t;
    _face.LeftEye.InertiaTransformation.Current = t;

    _face.RightEye.InertiaTransformation.Origin  = t;
    _face.RightEye.InertiaTransformation.Destin  = t;
    _face.RightEye.InertiaTransformation.Current = t;
}

void InertiaAssistant::Reset() {
    _tiltInit = false;
    _tiltX = 0.0f;
    _tiltY = 0.0f;
    _velocityX = 0;
    _velocityY = 0;
    _positionX = 0;
    _positionY = 0;
    _lastGyroX = 0;
    _lastGyroY = 0;
    _lastGyroZ = 0;
    _lastUpdateTime = 0;
    _lastLoggedPositionMag = 0;
}
