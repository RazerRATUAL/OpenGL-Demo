#include "Camera.hpp"
#include <algorithm>
#include <cmath>

namespace gps {

    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp)
        : cameraPosition(cameraPosition), worldUp(glm::normalize(cameraUp)) {
        glm::vec3 front = glm::normalize(cameraTarget - cameraPosition);
        pitch = glm::degrees(std::asin(glm::clamp(front.y, -1.0f, 1.0f)));
        yaw = glm::degrees(std::atan2(front.z, front.x));
        updateCameraVectors();
    }

    glm::mat4 Camera::getViewMatrix() const {
        return glm::lookAt(cameraPosition, cameraPosition + cameraFrontDirection, cameraUpDirection);
    }

    glm::vec3 Camera::getPosition() const {
        return cameraPosition;
    }

    glm::vec3 Camera::getFrontDirection() const {
        return cameraFrontDirection;
    }

    void Camera::setPosition(const glm::vec3& position) {
        cameraPosition = position;
    }

    void Camera::setPose(const glm::vec3& position, const glm::vec3& target) {
        cameraPosition = position;
        glm::vec3 front = glm::normalize(target - position);
        pitch = glm::clamp(glm::degrees(std::asin(glm::clamp(front.y, -1.0f, 1.0f))), -85.0f, 85.0f);
        yaw = glm::degrees(std::atan2(front.z, front.x));
        updateCameraVectors();
    }

    glm::vec3 Camera::computeMoveOffset(MOVE_DIRECTION direction, float speed) const {
        switch (direction) {
            case MOVE_FORWARD:  return cameraFrontDirection * speed;
            case MOVE_BACKWARD: return -cameraFrontDirection * speed;
            case MOVE_RIGHT:    return cameraRightDirection * speed;
            case MOVE_LEFT:     return -cameraRightDirection * speed;
            case MOVE_UP:       return worldUp * speed;
            case MOVE_DOWN:     return -worldUp * speed;
        }
        return glm::vec3(0.0f);
    }

    void Camera::move(MOVE_DIRECTION direction, float speed) {
        cameraPosition += computeMoveOffset(direction, speed);
    }

    void Camera::rotate(float pitchDelta, float yawDelta) {
        pitch = glm::clamp(pitch + pitchDelta, -85.0f, 85.0f);
        yaw += yawDelta;
        updateCameraVectors();
    }

    void Camera::updateCameraVectors() {
        glm::vec3 front;
        front.x = std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        front.y = std::sin(glm::radians(pitch));
        front.z = std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        cameraFrontDirection = glm::normalize(front);
        cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, worldUp));
        cameraUpDirection = glm::normalize(glm::cross(cameraRightDirection, cameraFrontDirection));
    }
}
