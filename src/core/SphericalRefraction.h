#pragma once

namespace phy104::SphericalRefraction {

// Paraxial, left-to-right refraction at a spherical interface. Distances are in metres;
// R is positive when its centre is on the outgoing side, s is positive for a real object,
// and s' is positive for a real image. The input is a finite nonzero radius; a plane
// interface is approached as |R| grows, not by setting R to zero.
struct Input {
    double incidentIndex = 1.0;
    double transmittedIndex = 1.5;
    double radius = 0.1;
    double objectDistance = 0.3;
};

enum class Status { Image, AtInfinity, InvalidInput, OutOfRange };
struct Result {
    Status status = Status::InvalidInput;
    double power = 0.0;          // dioptres, 1/m
    double imageDistance = 0.0;  // metres; meaningful only for Image
    double magnification = 0.0;  // meaningful only for Image
};

// No NaN or infinity is returned, including for a focal object or numerical overflow.
Result analyse(const Input& in);

} // namespace phy104::SphericalRefraction
