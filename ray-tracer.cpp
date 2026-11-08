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

/// Width of the final image
const int w = 640;

/// Height of the final image
const int h = 640;

/// The 1d array for storing the pixel we have generated
unsigned char pixels[w * h * 3];

// The Cornell box: five walls made of two triangles each, open in front
// Left Wall
Triangle triangle01 = Triangle{Vector3{-1, 1, -2}, Vector3{-1, 1, -1}, Vector3{-1, -1, -2}};
Triangle triangle02 = Triangle{Vector3{-1, 1, -1}, Vector3{-1, -1, -1}, Vector3{-1, -1, -2}};

// Right Wall
Triangle triangle03 = Triangle{Vector3{1, 1, -1}, Vector3{1, 1, -2}, Vector3{1, -1, -2}};
Triangle triangle04 = Triangle{Vector3{1, -1, -1}, Vector3{1, 1, -1}, Vector3{1, -1, -2}};

// Top Wall
Triangle triangle05 = Triangle{Vector3{-1, 1, -1}, Vector3{-1, 1, -2}, Vector3{1, 1, -2}};
Triangle triangle06 = Triangle{Vector3{1, 1, -1}, Vector3{-1, 1, -1}, Vector3{1, 1, -2}};

// Bottom Wall
Triangle triangle07 = Triangle{Vector3{-1, -1, -2}, Vector3{-1, -1, -1}, Vector3{1, -1, -2}};
Triangle triangle08 = Triangle{Vector3{-1, -1, -1}, Vector3{1, -1, -1}, Vector3{1, -1, -2}};

// Back Wall
Triangle triangle09 = Triangle{Vector3{-1, 1, -2}, Vector3{-1, -1, -2}, Vector3{1, -1, -2}};
Triangle triangle10 = Triangle{Vector3{1, 1, -2}, Vector3{-1, 1, -2}, Vector3{1, -1, -2}};

vector<Triangle> triangles = {
    triangle01, triangle02,
    triangle03, triangle04,
    triangle05, triangle06,
    triangle07, triangle08,
    triangle09, triangle10};

Vector3 background_color = Vector3{0, 128, 0};

// Reads an OBJ file and returns its triangles
vector<Triangle> load_obj(string path)
{
  vector<Vector3> vertices;
  vector<Triangle> obj_triangles;

  for (string line : readLines(path))
  {
    // Split the line on spaces, skipping the empty pieces from double spaces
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

    // Skip anything behind the ray, too close to its start (prevents speckling), or farther than the closest hit
    if (t > closest_t || t <= 0.0001)
      continue;

    // cout << abc << " " << d << " " << t << endl;

    Vector3 collision_point = direction * t + origin;

    // Inside test: the three smaller areas should add up to the whole triangle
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

    // Allow a little float error; NaN means no hit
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


// Returns the color a ray sees, bouncing off surfaces for reflections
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

      Vector3 base_color = Vector3{255, 255, 255};
      Vector3 light_direction = Vector3{.5, 1, .5}.normalize();

      // Ambient: a little light everywhere
      Vector3 ambient = base_color * .1;
      Vector3 normal = p.normalize();

      // Diffuse: brighter when facing the light
      float strength = max(0.f, light_direction.dot(normal));

      Vector3 diffuse = base_color * strength;
      // Shadow: if something blocks the light, no diffuse
      if(trace_ray_distance(collision_point, light_direction) != INFINITY){
        diffuse = Vector3{0,0,0};
      }


      Vector3 reflective = Vector3{0, 0, 0};

      // Reflection: bounce the ray off the surface and trace it again (false turns it off)
      if(true){
        Vector3 reflective_direction = direction - normal * 2 * normal.dot(direction);
        // Half the color comes from the reflection and half from the surface
        reflective = trace_ray(collision_point, reflective_direction, bounces - 1) * .5;
        diffuse *=.5;
        ambient *= .5;

      }

      // Final color: ambient + diffuse + reflective
      Vector3 _color = ambient + diffuse + reflective;

      color = _color;
     
    }
  }
  return color;
}

int main()
{
  // Replace the Cornell box with the triangles from the OBJ file
  triangles = load_obj("simple.obj");
  cout << "Loaded " << triangles.size() << " triangles" << endl;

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
