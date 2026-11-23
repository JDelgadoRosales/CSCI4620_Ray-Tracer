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

// Blue sky
Vector3 background_color = Vector3{0, 71, 171};

// Sun sits low on the right, long shadows
Vector3 sun_direction = Vector3{.7, .6, .6}.normalize();

// Sun color: red/orange
Vector3 sun_color = Vector3{1.0, .55, .3};

// Ambient light
Vector3 ambient_light = Vector3{.12, .1, .18};

// Fill light
Vector3 fill_direction = Vector3{-.7, .4, .3}.normalize();
Vector3 fill_color = Vector3{.1, .12, .25};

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
