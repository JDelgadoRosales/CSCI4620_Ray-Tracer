/// Include the image write library and enable it
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <iostream>
#include <vector>
#include <algorithm>
#include "Vector3.hpp"
#include "Triangle.hpp"
#include "file_util.h"

using namespace std;

/// Width
const int w = 640;

/// Height
const int h = 640;

/// 1d array for storing pixel generated
unsigned char pixels[w * h * 3];

vector<Triangle> triangles;

// Sunset sky
Vector3 background_color = Vector3{190, 98, 95};

// Sun sits low in front of the camera, so shadows stretch toward you
Vector3 sun_direction = Vector3{.3, .25, -1}.normalize();

// Sun color: red/orange
Vector3 sun_color = Vector3{1.0, .6, .35};

// Ambient light
Vector3 ambient_light = Vector3{.45, .28, .25};

// Fill light
Vector3 fill_direction = Vector3{-.7, .4, .3}.normalize();
Vector3 fill_color = Vector3{.12, .1, .22};

// Reads an OBJ file and returns its triangles
vector<Triangle> load_obj(string path)
{
  vector<Vector3> vertices;
  vector<Triangle> obj_triangles;

  for (string line : readLines(path))
  {
    vector<string> parts;
    for (string part : split(line, ' '))
      if (part != "")
        parts.push_back(part);

    if (parts.size() == 0)
      continue;

    // v x y z: save the vertex position
    if (parts[0] == "v")
      vertices.push_back(Vector3{stof(parts[1]), stof(parts[2]), stof(parts[3])});

    // f a/b/c a/b/c a/b/c: build a triangle from the first number of each corner
    if (parts[0] == "f")
    {
      int one = stoi(split(parts[1], '/')[0]) - 1; // OBJ counts from 1, vectors from 0
      int two = stoi(split(parts[2], '/')[0]) - 1;
      int three = stoi(split(parts[3], '/')[0]) - 1;
      obj_triangles.push_back(Triangle{vertices[one], vertices[two], vertices[three]});
    }
  }

  return obj_triangles;
}

// How far a ray goes before it hits something
float trace_ray_distance(Vector3 origin, Vector3 direction)
{
  float closest_t = INFINITY;

  for (const Triangle &triangle : triangles)
  {

    // Find where we hit the plane
    Vector3 edge_one = triangle.one - triangle.two;
    Vector3 edge_two = triangle.three - triangle.two;
    Vector3 p = edge_two.cross(edge_one);
    Vector3 abc = p.normalize();
    float d = -abc.dot(triangle.one);

    float t = -(abc.dot(origin) + d) / abc.dot(direction);

    if (t > closest_t || t <= 0.0001)
      continue;

    // cout << abc << " " << d << " " << t << endl;

    Vector3 collision_point = direction * t + origin;

    // Is the hit inside?
    Vector3 minus_one = collision_point - triangle.one;
    Vector3 minus_two = collision_point - triangle.two;
    Vector3 minus_three = collision_point - triangle.three;

    float triangle_area = p.length() / 2;

    float area_one = minus_two.cross(minus_three).length() / 2;
    float area_two = minus_three.cross(minus_one).length() / 2;
    float area_three = minus_one.cross(minus_two).length() / 2;

    float u = area_one / triangle_area;
    float v = area_two / triangle_area;
    float a = area_three / triangle_area;

    float sum = u + v + a;

    float diff = abs(1 - sum);

    if (diff > .00001 || isnan(sum))
    {
      // I'm not in the triangle
    }
    else
    {
      // I'm in the triangle
      closest_t = t;

      
     
    }
  }
  return closest_t;
}


// Follows a ray and returns the color it sees (bounces for reflections)
Vector3 trace_ray(Vector3 origin, Vector3 direction, int bounces = 2000)
{
  Vector3 color = Vector3{background_color.x, background_color.y, background_color.z};
  // Stop once the ray has bounced too many times
  if(bounces <= 0)
    return background_color;

  float closest_t = 1000000;

  // Same hit test as trace_ray_distance, but this one also works out the color
  for (const Triangle &triangle : triangles)
  {

    // Find where we hit the plane
    Vector3 edge_one = triangle.one - triangle.two;
    Vector3 edge_two = triangle.three - triangle.two;
    Vector3 p = edge_two.cross(edge_one);
    Vector3 abc = p.normalize();
    float d = -abc.dot(triangle.one);

    float t = -(abc.dot(origin) + d) / abc.dot(direction);

    if (t > closest_t || t <= 0.0001)
      continue;

    // cout << abc << " " << d << " " << t << endl;

    Vector3 collision_point = direction * t + origin;

    Vector3 minus_one = collision_point - triangle.one;
    Vector3 minus_two = collision_point - triangle.two;
    Vector3 minus_three = collision_point - triangle.three;

    float triangle_area = p.length() / 2;

    float area_one = minus_two.cross(minus_three).length() / 2;
    float area_two = minus_three.cross(minus_one).length() / 2;
    float area_three = minus_one.cross(minus_two).length() / 2;

    float u = area_one / triangle_area;
    float v = area_two / triangle_area;
    float a = area_three / triangle_area;

    float sum = u + v + a;

    float diff = abs(1 - sum);

    if (diff > .00001 || isnan(sum))
    {
      // I'm not in the triangle
    }
    else
    {
      // I'm in the triangle
      closest_t = t;

      // Each triangle's own color
      Vector3 base_color = triangle.color;
      Vector3 normal = p.normalize();

      Vector3 arriving_light = ambient_light;

      // Sun: brighter when facing it, none if something blocks it (shadow)
      float sun_strength = max(0.f, sun_direction.dot(normal));
      if(trace_ray_distance(collision_point, sun_direction) == INFINITY){
        arriving_light += sun_color * sun_strength;
      }

      // Fill light: dimmer and from the other side
      float fill_strength = max(0.f, fill_direction.dot(normal));
      if(trace_ray_distance(collision_point, fill_direction) == INFINITY){
        arriving_light += fill_color * fill_strength;
      }

      // Surface color times the light that reached it, one channel at a time
      Vector3 diffuse = Vector3{base_color.x * arriving_light.x, base_color.y * arriving_light.y, base_color.z * arriving_light.z};

      Vector3 reflective = Vector3{0, 0, 0};

      // Reflection: only for surfaces that reflect, mixed in by how reflective they are
      if(triangle.reflectiveness > 0){
        Vector3 reflective_direction = direction - normal * 2 * normal.dot(direction);
        reflective = trace_ray(collision_point, reflective_direction, bounces - 1) * triangle.reflectiveness;
        diffuse *= 1 - triangle.reflectiveness;
      }

      // Final color: lit surface + reflective
      Vector3 _color = diffuse + reflective;

      color = _color;
     
    }
  }
  return color;
}

int main()
{
  // Sand ground: two big triangles at y = -1
  Vector3 sand = Vector3{222, 190, 140};
  triangles.push_back(Triangle{Vector3{-50, -1, -100}, Vector3{-50, -1, 1}, Vector3{50, -1, 1}, sand, 0});
  triangles.push_back(Triangle{Vector3{-50, -1, -100}, Vector3{50, -1, 1}, Vector3{50, -1, -100}, sand, 0});

  // Cactus: green, built from five boxes (each box has 6 sides, 2 triangles per side)
  Vector3 green = Vector3{60, 130, 60};

  // Cactus trunk
  triangles.push_back(Triangle{Vector3{1.32, -1, -4.82}, Vector3{1.68, -1, -4.82}, Vector3{1.68, 1.4, -4.82}, green, 0}); // front
  triangles.push_back(Triangle{Vector3{1.32, -1, -4.82}, Vector3{1.68, 1.4, -4.82}, Vector3{1.32, 1.4, -4.82}, green, 0});
  triangles.push_back(Triangle{Vector3{1.68, -1, -5.18}, Vector3{1.32, -1, -5.18}, Vector3{1.32, 1.4, -5.18}, green, 0}); // back
  triangles.push_back(Triangle{Vector3{1.68, -1, -5.18}, Vector3{1.32, 1.4, -5.18}, Vector3{1.68, 1.4, -5.18}, green, 0});
  triangles.push_back(Triangle{Vector3{1.68, -1, -4.82}, Vector3{1.68, -1, -5.18}, Vector3{1.68, 1.4, -5.18}, green, 0}); // right
  triangles.push_back(Triangle{Vector3{1.68, -1, -4.82}, Vector3{1.68, 1.4, -5.18}, Vector3{1.68, 1.4, -4.82}, green, 0});
  triangles.push_back(Triangle{Vector3{1.32, -1, -5.18}, Vector3{1.32, -1, -4.82}, Vector3{1.32, 1.4, -4.82}, green, 0}); // left
  triangles.push_back(Triangle{Vector3{1.32, -1, -5.18}, Vector3{1.32, 1.4, -4.82}, Vector3{1.32, 1.4, -5.18}, green, 0});
  triangles.push_back(Triangle{Vector3{1.32, 1.4, -4.82}, Vector3{1.68, 1.4, -4.82}, Vector3{1.68, 1.4, -5.18}, green, 0}); // top
  triangles.push_back(Triangle{Vector3{1.32, 1.4, -4.82}, Vector3{1.68, 1.4, -5.18}, Vector3{1.32, 1.4, -5.18}, green, 0});
  triangles.push_back(Triangle{Vector3{1.32, -1, -5.18}, Vector3{1.68, -1, -5.18}, Vector3{1.68, -1, -4.82}, green, 0}); // bottom
  triangles.push_back(Triangle{Vector3{1.32, -1, -5.18}, Vector3{1.68, -1, -4.82}, Vector3{1.32, -1, -4.82}, green, 0});

  // Cactus left arm, sideways part
  triangles.push_back(Triangle{Vector3{.95, .1, -4.88}, Vector3{1.32, .1, -4.88}, Vector3{1.32, .3, -4.88}, green, 0}); // front
  triangles.push_back(Triangle{Vector3{.95, .1, -4.88}, Vector3{1.32, .3, -4.88}, Vector3{.95, .3, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{1.32, .1, -5.12}, Vector3{.95, .1, -5.12}, Vector3{.95, .3, -5.12}, green, 0}); // back
  triangles.push_back(Triangle{Vector3{1.32, .1, -5.12}, Vector3{.95, .3, -5.12}, Vector3{1.32, .3, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{1.32, .1, -4.88}, Vector3{1.32, .1, -5.12}, Vector3{1.32, .3, -5.12}, green, 0}); // right
  triangles.push_back(Triangle{Vector3{1.32, .1, -4.88}, Vector3{1.32, .3, -5.12}, Vector3{1.32, .3, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{.95, .1, -5.12}, Vector3{.95, .1, -4.88}, Vector3{.95, .3, -4.88}, green, 0}); // left
  triangles.push_back(Triangle{Vector3{.95, .1, -5.12}, Vector3{.95, .3, -4.88}, Vector3{.95, .3, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{.95, .3, -4.88}, Vector3{1.32, .3, -4.88}, Vector3{1.32, .3, -5.12}, green, 0}); // top
  triangles.push_back(Triangle{Vector3{.95, .3, -4.88}, Vector3{1.32, .3, -5.12}, Vector3{.95, .3, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{.95, .1, -5.12}, Vector3{1.32, .1, -5.12}, Vector3{1.32, .1, -4.88}, green, 0}); // bottom
  triangles.push_back(Triangle{Vector3{.95, .1, -5.12}, Vector3{1.32, .1, -4.88}, Vector3{.95, .1, -4.88}, green, 0});

  // Cactus left arm, upward part
  triangles.push_back(Triangle{Vector3{.95, .3, -4.88}, Vector3{1.15, .3, -4.88}, Vector3{1.15, .9, -4.88}, green, 0}); // front
  triangles.push_back(Triangle{Vector3{.95, .3, -4.88}, Vector3{1.15, .9, -4.88}, Vector3{.95, .9, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{1.15, .3, -5.12}, Vector3{.95, .3, -5.12}, Vector3{.95, .9, -5.12}, green, 0}); // back
  triangles.push_back(Triangle{Vector3{1.15, .3, -5.12}, Vector3{.95, .9, -5.12}, Vector3{1.15, .9, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{1.15, .3, -4.88}, Vector3{1.15, .3, -5.12}, Vector3{1.15, .9, -5.12}, green, 0}); // right
  triangles.push_back(Triangle{Vector3{1.15, .3, -4.88}, Vector3{1.15, .9, -5.12}, Vector3{1.15, .9, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{.95, .3, -5.12}, Vector3{.95, .3, -4.88}, Vector3{.95, .9, -4.88}, green, 0}); // left
  triangles.push_back(Triangle{Vector3{.95, .3, -5.12}, Vector3{.95, .9, -4.88}, Vector3{.95, .9, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{.95, .9, -4.88}, Vector3{1.15, .9, -4.88}, Vector3{1.15, .9, -5.12}, green, 0}); // top
  triangles.push_back(Triangle{Vector3{.95, .9, -4.88}, Vector3{1.15, .9, -5.12}, Vector3{.95, .9, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{.95, .3, -5.12}, Vector3{1.15, .3, -5.12}, Vector3{1.15, .3, -4.88}, green, 0}); // bottom
  triangles.push_back(Triangle{Vector3{.95, .3, -5.12}, Vector3{1.15, .3, -4.88}, Vector3{.95, .3, -4.88}, green, 0});

  // Cactus right arm, sideways part
  triangles.push_back(Triangle{Vector3{1.68, .4, -4.88}, Vector3{2, .4, -4.88}, Vector3{2, .6, -4.88}, green, 0}); // front
  triangles.push_back(Triangle{Vector3{1.68, .4, -4.88}, Vector3{2, .6, -4.88}, Vector3{1.68, .6, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{2, .4, -5.12}, Vector3{1.68, .4, -5.12}, Vector3{1.68, .6, -5.12}, green, 0}); // back
  triangles.push_back(Triangle{Vector3{2, .4, -5.12}, Vector3{1.68, .6, -5.12}, Vector3{2, .6, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{2, .4, -4.88}, Vector3{2, .4, -5.12}, Vector3{2, .6, -5.12}, green, 0}); // right
  triangles.push_back(Triangle{Vector3{2, .4, -4.88}, Vector3{2, .6, -5.12}, Vector3{2, .6, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{1.68, .4, -5.12}, Vector3{1.68, .4, -4.88}, Vector3{1.68, .6, -4.88}, green, 0}); // left
  triangles.push_back(Triangle{Vector3{1.68, .4, -5.12}, Vector3{1.68, .6, -4.88}, Vector3{1.68, .6, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{1.68, .6, -4.88}, Vector3{2, .6, -4.88}, Vector3{2, .6, -5.12}, green, 0}); // top
  triangles.push_back(Triangle{Vector3{1.68, .6, -4.88}, Vector3{2, .6, -5.12}, Vector3{1.68, .6, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{1.68, .4, -5.12}, Vector3{2, .4, -5.12}, Vector3{2, .4, -4.88}, green, 0}); // bottom
  triangles.push_back(Triangle{Vector3{1.68, .4, -5.12}, Vector3{2, .4, -4.88}, Vector3{1.68, .4, -4.88}, green, 0});

  // Cactus right arm, upward part
  triangles.push_back(Triangle{Vector3{1.8, .6, -4.88}, Vector3{2, .6, -4.88}, Vector3{2, 1.1, -4.88}, green, 0}); // front
  triangles.push_back(Triangle{Vector3{1.8, .6, -4.88}, Vector3{2, 1.1, -4.88}, Vector3{1.8, 1.1, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{2, .6, -5.12}, Vector3{1.8, .6, -5.12}, Vector3{1.8, 1.1, -5.12}, green, 0}); // back
  triangles.push_back(Triangle{Vector3{2, .6, -5.12}, Vector3{1.8, 1.1, -5.12}, Vector3{2, 1.1, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{2, .6, -4.88}, Vector3{2, .6, -5.12}, Vector3{2, 1.1, -5.12}, green, 0}); // right
  triangles.push_back(Triangle{Vector3{2, .6, -4.88}, Vector3{2, 1.1, -5.12}, Vector3{2, 1.1, -4.88}, green, 0});
  triangles.push_back(Triangle{Vector3{1.8, .6, -5.12}, Vector3{1.8, .6, -4.88}, Vector3{1.8, 1.1, -4.88}, green, 0}); // left
  triangles.push_back(Triangle{Vector3{1.8, .6, -5.12}, Vector3{1.8, 1.1, -4.88}, Vector3{1.8, 1.1, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{1.8, 1.1, -4.88}, Vector3{2, 1.1, -4.88}, Vector3{2, 1.1, -5.12}, green, 0}); // top
  triangles.push_back(Triangle{Vector3{1.8, 1.1, -4.88}, Vector3{2, 1.1, -5.12}, Vector3{1.8, 1.1, -5.12}, green, 0});
  triangles.push_back(Triangle{Vector3{1.8, .6, -5.12}, Vector3{2, .6, -5.12}, Vector3{2, .6, -4.88}, green, 0}); // bottom
  triangles.push_back(Triangle{Vector3{1.8, .6, -5.12}, Vector3{2, .6, -4.88}, Vector3{1.8, .6, -4.88}, green, 0});

  // Second cactus: shorter, one arm, farther back on the left
  Vector3 green_two = Vector3{70, 140, 65};

  // Second cactus trunk
  triangles.push_back(Triangle{Vector3{-2.65, -1, -8.85}, Vector3{-2.35, -1, -8.85}, Vector3{-2.35, .6, -8.85}, green_two, 0}); // front
  triangles.push_back(Triangle{Vector3{-2.65, -1, -8.85}, Vector3{-2.35, .6, -8.85}, Vector3{-2.65, .6, -8.85}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.35, -1, -9.15}, Vector3{-2.65, -1, -9.15}, Vector3{-2.65, .6, -9.15}, green_two, 0}); // back
  triangles.push_back(Triangle{Vector3{-2.35, -1, -9.15}, Vector3{-2.65, .6, -9.15}, Vector3{-2.35, .6, -9.15}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.35, -1, -8.85}, Vector3{-2.35, -1, -9.15}, Vector3{-2.35, .6, -9.15}, green_two, 0}); // right
  triangles.push_back(Triangle{Vector3{-2.35, -1, -8.85}, Vector3{-2.35, .6, -9.15}, Vector3{-2.35, .6, -8.85}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.65, -1, -9.15}, Vector3{-2.65, -1, -8.85}, Vector3{-2.65, .6, -8.85}, green_two, 0}); // left
  triangles.push_back(Triangle{Vector3{-2.65, -1, -9.15}, Vector3{-2.65, .6, -8.85}, Vector3{-2.65, .6, -9.15}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.65, .6, -8.85}, Vector3{-2.35, .6, -8.85}, Vector3{-2.35, .6, -9.15}, green_two, 0}); // top
  triangles.push_back(Triangle{Vector3{-2.65, .6, -8.85}, Vector3{-2.35, .6, -9.15}, Vector3{-2.65, .6, -9.15}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.65, -1, -9.15}, Vector3{-2.35, -1, -9.15}, Vector3{-2.35, -1, -8.85}, green_two, 0}); // bottom
  triangles.push_back(Triangle{Vector3{-2.65, -1, -9.15}, Vector3{-2.35, -1, -8.85}, Vector3{-2.65, -1, -8.85}, green_two, 0});

  // Second cactus arm, sideways part
  triangles.push_back(Triangle{Vector3{-2.35, -.3, -8.9}, Vector3{-2.05, -.3, -8.9}, Vector3{-2.05, -.12, -8.9}, green_two, 0}); // front
  triangles.push_back(Triangle{Vector3{-2.35, -.3, -8.9}, Vector3{-2.05, -.12, -8.9}, Vector3{-2.35, -.12, -8.9}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.05, -.3, -9.1}, Vector3{-2.35, -.3, -9.1}, Vector3{-2.35, -.12, -9.1}, green_two, 0}); // back
  triangles.push_back(Triangle{Vector3{-2.05, -.3, -9.1}, Vector3{-2.35, -.12, -9.1}, Vector3{-2.05, -.12, -9.1}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.05, -.3, -8.9}, Vector3{-2.05, -.3, -9.1}, Vector3{-2.05, -.12, -9.1}, green_two, 0}); // right
  triangles.push_back(Triangle{Vector3{-2.05, -.3, -8.9}, Vector3{-2.05, -.12, -9.1}, Vector3{-2.05, -.12, -8.9}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.35, -.3, -9.1}, Vector3{-2.35, -.3, -8.9}, Vector3{-2.35, -.12, -8.9}, green_two, 0}); // left
  triangles.push_back(Triangle{Vector3{-2.35, -.3, -9.1}, Vector3{-2.35, -.12, -8.9}, Vector3{-2.35, -.12, -9.1}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.35, -.12, -8.9}, Vector3{-2.05, -.12, -8.9}, Vector3{-2.05, -.12, -9.1}, green_two, 0}); // top
  triangles.push_back(Triangle{Vector3{-2.35, -.12, -8.9}, Vector3{-2.05, -.12, -9.1}, Vector3{-2.35, -.12, -9.1}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.35, -.3, -9.1}, Vector3{-2.05, -.3, -9.1}, Vector3{-2.05, -.3, -8.9}, green_two, 0}); // bottom
  triangles.push_back(Triangle{Vector3{-2.35, -.3, -9.1}, Vector3{-2.05, -.3, -8.9}, Vector3{-2.35, -.3, -8.9}, green_two, 0});

  // Second cactus arm, upward part
  triangles.push_back(Triangle{Vector3{-2.23, -.12, -8.9}, Vector3{-2.05, -.12, -8.9}, Vector3{-2.05, .3, -8.9}, green_two, 0}); // front
  triangles.push_back(Triangle{Vector3{-2.23, -.12, -8.9}, Vector3{-2.05, .3, -8.9}, Vector3{-2.23, .3, -8.9}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.05, -.12, -9.1}, Vector3{-2.23, -.12, -9.1}, Vector3{-2.23, .3, -9.1}, green_two, 0}); // back
  triangles.push_back(Triangle{Vector3{-2.05, -.12, -9.1}, Vector3{-2.23, .3, -9.1}, Vector3{-2.05, .3, -9.1}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.05, -.12, -8.9}, Vector3{-2.05, -.12, -9.1}, Vector3{-2.05, .3, -9.1}, green_two, 0}); // right
  triangles.push_back(Triangle{Vector3{-2.05, -.12, -8.9}, Vector3{-2.05, .3, -9.1}, Vector3{-2.05, .3, -8.9}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.23, -.12, -9.1}, Vector3{-2.23, -.12, -8.9}, Vector3{-2.23, .3, -8.9}, green_two, 0}); // left
  triangles.push_back(Triangle{Vector3{-2.23, -.12, -9.1}, Vector3{-2.23, .3, -8.9}, Vector3{-2.23, .3, -9.1}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.23, .3, -8.9}, Vector3{-2.05, .3, -8.9}, Vector3{-2.05, .3, -9.1}, green_two, 0}); // top
  triangles.push_back(Triangle{Vector3{-2.23, .3, -8.9}, Vector3{-2.05, .3, -9.1}, Vector3{-2.23, .3, -9.1}, green_two, 0});
  triangles.push_back(Triangle{Vector3{-2.23, -.12, -9.1}, Vector3{-2.05, -.12, -9.1}, Vector3{-2.05, -.12, -8.9}, green_two, 0}); // bottom
  triangles.push_back(Triangle{Vector3{-2.23, -.12, -9.1}, Vector3{-2.05, -.12, -8.9}, Vector3{-2.23, -.12, -8.9}, green_two, 0});

  // Mesas: big flat-topped rocks far back, a wide base with a narrower top on it
  Vector3 mesa = Vector3{200, 95, 60};

  // Left mesa base
  triangles.push_back(Triangle{Vector3{-38, -1, -40}, Vector3{-12, -1, -40}, Vector3{-12, 3, -40}, mesa, 0}); // front
  triangles.push_back(Triangle{Vector3{-38, -1, -40}, Vector3{-12, 3, -40}, Vector3{-38, 3, -40}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-12, -1, -50}, Vector3{-38, -1, -50}, Vector3{-38, 3, -50}, mesa, 0}); // back
  triangles.push_back(Triangle{Vector3{-12, -1, -50}, Vector3{-38, 3, -50}, Vector3{-12, 3, -50}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-12, -1, -40}, Vector3{-12, -1, -50}, Vector3{-12, 3, -50}, mesa, 0}); // right
  triangles.push_back(Triangle{Vector3{-12, -1, -40}, Vector3{-12, 3, -50}, Vector3{-12, 3, -40}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-38, -1, -50}, Vector3{-38, -1, -40}, Vector3{-38, 3, -40}, mesa, 0}); // left
  triangles.push_back(Triangle{Vector3{-38, -1, -50}, Vector3{-38, 3, -40}, Vector3{-38, 3, -50}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-38, 3, -40}, Vector3{-12, 3, -40}, Vector3{-12, 3, -50}, mesa, 0}); // top
  triangles.push_back(Triangle{Vector3{-38, 3, -40}, Vector3{-12, 3, -50}, Vector3{-38, 3, -50}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-38, -1, -50}, Vector3{-12, -1, -50}, Vector3{-12, -1, -40}, mesa, 0}); // bottom
  triangles.push_back(Triangle{Vector3{-38, -1, -50}, Vector3{-12, -1, -40}, Vector3{-38, -1, -40}, mesa, 0});

  // Left mesa top
  triangles.push_back(Triangle{Vector3{-34, 3, -42}, Vector3{-17, 3, -42}, Vector3{-17, 9, -42}, mesa, 0}); // front
  triangles.push_back(Triangle{Vector3{-34, 3, -42}, Vector3{-17, 9, -42}, Vector3{-34, 9, -42}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-17, 3, -48}, Vector3{-34, 3, -48}, Vector3{-34, 9, -48}, mesa, 0}); // back
  triangles.push_back(Triangle{Vector3{-17, 3, -48}, Vector3{-34, 9, -48}, Vector3{-17, 9, -48}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-17, 3, -42}, Vector3{-17, 3, -48}, Vector3{-17, 9, -48}, mesa, 0}); // right
  triangles.push_back(Triangle{Vector3{-17, 3, -42}, Vector3{-17, 9, -48}, Vector3{-17, 9, -42}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-34, 3, -48}, Vector3{-34, 3, -42}, Vector3{-34, 9, -42}, mesa, 0}); // left
  triangles.push_back(Triangle{Vector3{-34, 3, -48}, Vector3{-34, 9, -42}, Vector3{-34, 9, -48}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-34, 9, -42}, Vector3{-17, 9, -42}, Vector3{-17, 9, -48}, mesa, 0}); // top
  triangles.push_back(Triangle{Vector3{-34, 9, -42}, Vector3{-17, 9, -48}, Vector3{-34, 9, -48}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-34, 3, -48}, Vector3{-17, 3, -48}, Vector3{-17, 3, -42}, mesa, 0}); // bottom
  triangles.push_back(Triangle{Vector3{-34, 3, -48}, Vector3{-17, 3, -42}, Vector3{-34, 3, -42}, mesa, 0});

  // Right mesa base
  triangles.push_back(Triangle{Vector3{16, -1, -46}, Vector3{34, -1, -46}, Vector3{34, 2.5, -46}, mesa, 0}); // front
  triangles.push_back(Triangle{Vector3{16, -1, -46}, Vector3{34, 2.5, -46}, Vector3{16, 2.5, -46}, mesa, 0});
  triangles.push_back(Triangle{Vector3{34, -1, -58}, Vector3{16, -1, -58}, Vector3{16, 2.5, -58}, mesa, 0}); // back
  triangles.push_back(Triangle{Vector3{34, -1, -58}, Vector3{16, 2.5, -58}, Vector3{34, 2.5, -58}, mesa, 0});
  triangles.push_back(Triangle{Vector3{34, -1, -46}, Vector3{34, -1, -58}, Vector3{34, 2.5, -58}, mesa, 0}); // right
  triangles.push_back(Triangle{Vector3{34, -1, -46}, Vector3{34, 2.5, -58}, Vector3{34, 2.5, -46}, mesa, 0});
  triangles.push_back(Triangle{Vector3{16, -1, -58}, Vector3{16, -1, -46}, Vector3{16, 2.5, -46}, mesa, 0}); // left
  triangles.push_back(Triangle{Vector3{16, -1, -58}, Vector3{16, 2.5, -46}, Vector3{16, 2.5, -58}, mesa, 0});
  triangles.push_back(Triangle{Vector3{16, 2.5, -46}, Vector3{34, 2.5, -46}, Vector3{34, 2.5, -58}, mesa, 0}); // top
  triangles.push_back(Triangle{Vector3{16, 2.5, -46}, Vector3{34, 2.5, -58}, Vector3{16, 2.5, -58}, mesa, 0});
  triangles.push_back(Triangle{Vector3{16, -1, -58}, Vector3{34, -1, -58}, Vector3{34, -1, -46}, mesa, 0}); // bottom
  triangles.push_back(Triangle{Vector3{16, -1, -58}, Vector3{34, -1, -46}, Vector3{16, -1, -46}, mesa, 0});

  // Right mesa top
  triangles.push_back(Triangle{Vector3{20, 2.5, -48}, Vector3{30, 2.5, -48}, Vector3{30, 8, -48}, mesa, 0}); // front
  triangles.push_back(Triangle{Vector3{20, 2.5, -48}, Vector3{30, 8, -48}, Vector3{20, 8, -48}, mesa, 0});
  triangles.push_back(Triangle{Vector3{30, 2.5, -56}, Vector3{20, 2.5, -56}, Vector3{20, 8, -56}, mesa, 0}); // back
  triangles.push_back(Triangle{Vector3{30, 2.5, -56}, Vector3{20, 8, -56}, Vector3{30, 8, -56}, mesa, 0});
  triangles.push_back(Triangle{Vector3{30, 2.5, -48}, Vector3{30, 2.5, -56}, Vector3{30, 8, -56}, mesa, 0}); // right
  triangles.push_back(Triangle{Vector3{30, 2.5, -48}, Vector3{30, 8, -56}, Vector3{30, 8, -48}, mesa, 0});
  triangles.push_back(Triangle{Vector3{20, 2.5, -56}, Vector3{20, 2.5, -48}, Vector3{20, 8, -48}, mesa, 0}); // left
  triangles.push_back(Triangle{Vector3{20, 2.5, -56}, Vector3{20, 8, -48}, Vector3{20, 8, -56}, mesa, 0});
  triangles.push_back(Triangle{Vector3{20, 8, -48}, Vector3{30, 8, -48}, Vector3{30, 8, -56}, mesa, 0}); // top
  triangles.push_back(Triangle{Vector3{20, 8, -48}, Vector3{30, 8, -56}, Vector3{20, 8, -56}, mesa, 0});
  triangles.push_back(Triangle{Vector3{20, 2.5, -56}, Vector3{30, 2.5, -56}, Vector3{30, 2.5, -48}, mesa, 0}); // bottom
  triangles.push_back(Triangle{Vector3{20, 2.5, -56}, Vector3{30, 2.5, -48}, Vector3{20, 2.5, -48}, mesa, 0});

  // Far mesa
  triangles.push_back(Triangle{Vector3{-10, -1, -72}, Vector3{4, -1, -72}, Vector3{4, 5, -72}, mesa, 0}); // front
  triangles.push_back(Triangle{Vector3{-10, -1, -72}, Vector3{4, 5, -72}, Vector3{-10, 5, -72}, mesa, 0});
  triangles.push_back(Triangle{Vector3{4, -1, -80}, Vector3{-10, -1, -80}, Vector3{-10, 5, -80}, mesa, 0}); // back
  triangles.push_back(Triangle{Vector3{4, -1, -80}, Vector3{-10, 5, -80}, Vector3{4, 5, -80}, mesa, 0});
  triangles.push_back(Triangle{Vector3{4, -1, -72}, Vector3{4, -1, -80}, Vector3{4, 5, -80}, mesa, 0}); // right
  triangles.push_back(Triangle{Vector3{4, -1, -72}, Vector3{4, 5, -80}, Vector3{4, 5, -72}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-10, -1, -80}, Vector3{-10, -1, -72}, Vector3{-10, 5, -72}, mesa, 0}); // left
  triangles.push_back(Triangle{Vector3{-10, -1, -80}, Vector3{-10, 5, -72}, Vector3{-10, 5, -80}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-10, 5, -72}, Vector3{4, 5, -72}, Vector3{4, 5, -80}, mesa, 0}); // top
  triangles.push_back(Triangle{Vector3{-10, 5, -72}, Vector3{4, 5, -80}, Vector3{-10, 5, -80}, mesa, 0});
  triangles.push_back(Triangle{Vector3{-10, -1, -80}, Vector3{4, -1, -80}, Vector3{4, -1, -72}, mesa, 0}); // bottom
  triangles.push_back(Triangle{Vector3{-10, -1, -80}, Vector3{4, -1, -72}, Vector3{-10, -1, -72}, mesa, 0});

  // Oasis: grass edge, then the pond on top of it
  Vector3 grass = Vector3{90, 150, 60};
  Vector3 water = Vector3{40, 90, 120};

  // Grass edge
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{1.129, -.999, -3.015}, Vector3{1.55, -.999, -3.65}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{.503, -.999, -2.452}, Vector3{1.129, -.999, -3.015}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{-.455, -.999, -2.566}, Vector3{.503, -.999, -2.452}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{-1.379, -.999, -2.874}, Vector3{-.455, -.999, -2.566}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{-1.317, -.999, -3.65}, Vector3{-1.379, -.999, -2.874}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{-1.254, -.999, -4.355}, Vector3{-1.317, -.999, -3.65}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{-.503, -.999, -4.848}, Vector3{-1.254, -.999, -4.355}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{.431, -.999, -4.677}, Vector3{-.503, -.999, -4.848}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{1.254, -.999, -4.355}, Vector3{.431, -.999, -4.677}, grass, 0});
  triangles.push_back(Triangle{Vector3{0, -.999, -3.65}, Vector3{1.55, -.999, -3.65}, Vector3{1.254, -.999, -4.355}, grass, 0});

  // Pond: shiny, mirrors the sky and whatever is behind it
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{.874, -.998, -3.15}, Vector3{1.2, -.998, -3.6}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{.389, -.998, -2.751}, Vector3{.874, -.998, -3.15}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{-.352, -.998, -2.832}, Vector3{.389, -.998, -2.751}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{-1.068, -.998, -3.05}, Vector3{-.352, -.998, -2.832}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{-1.02, -.998, -3.6}, Vector3{-1.068, -.998, -3.05}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{-.971, -.998, -4.1}, Vector3{-1.02, -.998, -3.6}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{-.389, -.998, -4.449}, Vector3{-.971, -.998, -4.1}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{.334, -.998, -4.328}, Vector3{-.389, -.998, -4.449}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{.971, -.998, -4.1}, Vector3{.334, -.998, -4.328}, water, .7});
  triangles.push_back(Triangle{Vector3{0, -.998, -3.6}, Vector3{1.2, -.998, -3.6}, Vector3{.971, -.998, -4.1}, water, .7});

  cout << "Scene has " << triangles.size() << " triangles" << endl;

  Vector3 camera_origin = Vector3{0, 0, 1};
  Vector3 camera_look_at = Vector3{0, 0, 0};
  Vector3 camera_up = Vector3{0, 1, 0};

  /// Loop over each line doing down
  for (int y = 0; y < h; y++)
  {
    /// While going down, loop over every pixel going right
    for (int x = 0; x < w; x++)
    {

      /// Figure out our index in the 1d array of pixels
      int index = y * w * 3 + x * 3;

      /// The value of the red channel (0-255)
      unsigned char r = background_color.x;

      /// The value of the green channel (0-255)
      unsigned char g = background_color.y;

      /// The value of the blue channel (0-255)
      unsigned char b = background_color.z;

      // Turn this pixel into a point on the image plane
      Vector3 target{
          x / (float)w * 2 - 1, -(y / (float)h * 2 - 1), 0};

      Vector3 temp = (target - camera_origin);
      Vector3 ray = temp.normalize();

      // Trace this pixel's ray and use the color it brings back
      Vector3 color = trace_ray(camera_origin, ray);

      r = color.x;
      g = color.y;
      b = color.z;

      /// Assign the r, g, and b values to the pixel at index
      pixels[index] = r;
      pixels[index + 1] = g;
      pixels[index + 2] = b;
    }
  }

  /// Write the final image as a png
  stbi_write_png("image.png", w, h, 3, pixels, w * 3);
  return 0;
}
