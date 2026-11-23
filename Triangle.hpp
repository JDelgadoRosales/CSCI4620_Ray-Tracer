#ifndef TRIANGLE_4620
#define TRIANGLE_4620

#include "Vector3.hpp"

class Triangle{
  public:
  Vector3 one, two, three;
  Vector3 color = Vector3{255, 255, 255}; // white by default
  float reflectiveness = .5;              // half mirror by default
};


#endif