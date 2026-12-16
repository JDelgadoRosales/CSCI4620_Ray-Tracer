/// Include the image write library and enable it
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <iostream>
#include <vector>
#include <algorithm>
#include "Vector3.hpp"
#include "Triangle.hpp"
#include "file_util.h"
#include <map>
#include <thread>
#include <chrono>

using namespace std;

/// Width
const int w = 640;

/// Height
const int h = 640;

/// 1d array for storing pixel generated
unsigned char pixels[w * h * 3];

vector<Triangle> triangles;

// Web-Slinger's triangles go at the end of the list, scene_count marks where he starts
int scene_count = 0;

// Box around Web-Slinger (smallest and biggest x, y, z of his corners)
Vector3 box_min, box_max;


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

// Threading: true splits the rows across the CPU cores, false renders on one core like before
bool use_threads = true;

// Which Web-Slinger pose to load (both exported from my Blender file)
string webslinger_file = "webslinger_standing.obj";
// string webslinger_file = "webslinger_hat_tip.obj";

// Camera: where it sits (look_from), the point it looks at (look_at), and which way is up (look_up)
// Pick a shot by taking the // off its two lines and putting // on the others

// Straight ahead (default)
Vector3 look_from = Vector3{0, 0, -1};
Vector3 look_at = Vector3{0, 0, -2};

// Low angle from the side of the pond, looking up at him
// Vector3 look_from = Vector3{0.35, -0.75, -2.4};
// Vector3 look_at = Vector3{0, 0.1, -5.2};

// Close-up on his head and chest
// Vector3 look_from = Vector3{0.2, 0.5, -4.2};
// Vector3 look_at = Vector3{0, 0.45, -5.2};

Vector3 look_up = Vector3{0, 1, 0};

// A 3x3 matrix: multiplying a point by it dots the point with each row
struct Matrix
{
  Vector3 row0, row1, row2;

  Vector3 multiply(Vector3 v)
  {
    return Vector3{row0.dot(v), row1.dot(v), row2.dot(v)};
  }
};

// Reads a .mtl file and returns each material's color by name
map<string, Vector3> load_mtl(string path)
{
  map<string, Vector3> colors;
  string name;

  for (string line : readLines(path))
  {
    vector<string> parts;
    for (string part : split(line, ' '))
      if (part != "")
        parts.push_back(part);

    if (parts.size() == 0)
      continue;

    // newmtl name: a new material starts
    if (parts[0] == "newmtl")
      name = parts[1];

    // Kd r g b: the color, 0 to 1, so times 255
    if (parts[0] == "Kd")
      colors[name] = Vector3{stof(parts[1]) * 255, stof(parts[2]) * 255, stof(parts[3]) * 255};
  }

  return colors;
}

// Reads an OBJ file and returns its triangles
vector<Triangle> load_obj(string path)
{
  vector<Vector3> vertices;
  vector<Triangle> obj_triangles;
  map<string, Vector3> colors;
  Vector3 color = Vector3{255, 255, 255};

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

    // mtllib file: load the material colors that go with this OBJ
    if (parts[0] == "mtllib")
      colors = load_mtl(parts[1]);

    // usemtl name: the triangles after this line use this material's color
    if (parts[0] == "usemtl")
      color = colors[parts[1]];

    // f a/b/c a/b/c a/b/c: build a triangle from the first number of each corner
    if (parts[0] == "f")
    {
      int one = stoi(split(parts[1], '/')[0]) - 1; // OBJ counts from 1, vectors from 0
      int two = stoi(split(parts[2], '/')[0]) - 1;
      int three = stoi(split(parts[3], '/')[0]) - 1;
      obj_triangles.push_back(Triangle{vertices[one], vertices[two], vertices[three], color});
    }
  }

  return obj_triangles;
}

// Does the ray go through the box around Web-Slinger? If not, his triangles get skipped
bool hits_box(Vector3 origin, Vector3 direction)
{
  float o[3] = {origin.x, origin.y, origin.z};
  float d[3] = {direction.x, direction.y, direction.z};
  float low[3] = {box_min.x, box_min.y, box_min.z};
  float high[3] = {box_max.x, box_max.y, box_max.z};

  // Where the ray enters and leaves the box, one axis at a time
  float t_enter = -INFINITY;
  float t_leave = INFINITY;
  for (int i = 0; i < 3; i++)
  {
    float t1 = (low[i] - o[i]) / d[i];
    float t2 = (high[i] - o[i]) / d[i];
    t_enter = max(t_enter, min(t1, t2));
    t_leave = min(t_leave, max(t1, t2));
  }

  // Hit if it enters before it leaves, and the box is in front of the ray
  return t_enter <= t_leave && t_leave > 0;
}

// How far a ray goes before it hits something
float trace_ray_distance(Vector3 origin, Vector3 direction)
{
  float closest_t = INFINITY;

  // Only test Web-Slinger's triangles when the ray goes through his box
  int count = hits_box(origin, direction) ? triangles.size() : scene_count;
  for (int i = 0; i < count; i++)
  {
    const Triangle &triangle = triangles[i];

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
  // Only test Web-Slinger's triangles when the ray goes through his box
  int count = hits_box(origin, direction) ? triangles.size() : scene_count;
  for (int i = 0; i < count; i++)
  {
    const Triangle &triangle = triangles[i];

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

// Renders every step-th row, starting at first_row, so each thread gets its own rows
void render_rows(int first_row, int step)
{
  // After the camera move in main, the camera sits at the center looking down -z (like the lecture)
  Vector3 camera_origin = Vector3{0, 0, 0};

  /// Loop over each line doing down
  for (int y = first_row; y < h; y += step)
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
          x / (float)w * 2 - 1, -(y / (float)h * 2 - 1), -1}; // image plane 1 in front of the camera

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

  // Web-Slinger: my model exported from Blender, loaded with the OBJ parser
  scene_count = triangles.size();
  Vector3 offset = Vector3{0, -1, -5.2}; // feet on the sand, behind the oasis
  for (Triangle triangle : load_obj(webslinger_file))
  {
    triangle.one = triangle.one + offset;
    triangle.two = triangle.two + offset;
    triangle.three = triangle.three + offset;
    triangle.reflectiveness = 0;
    triangles.push_back(triangle);
  }

  // Camera change of basis from look from / look at / look up
  Vector3 forward = (look_at - look_from).normalize();
  Vector3 right = forward.cross(look_up).normalize();
  Vector3 up = right.cross(forward);
  Matrix camera = Matrix{right, up, forward * -1}; // the camera looks down -z, so its z row points backward

  // Move every corner into the camera's view: take away the camera's spot, then turn it
  for (Triangle &triangle : triangles)
  {
    triangle.one = camera.multiply(triangle.one - look_from);
    triangle.two = camera.multiply(triangle.two - look_from);
    triangle.three = camera.multiply(triangle.three - look_from);
  }

  // Lights are directions, so they only turn (no spot to take away)
  sun_direction = camera.multiply(sun_direction);
  fill_direction = camera.multiply(fill_direction);

  // Box around him: start at one corner, then stretch it to fit every corner
  box_min = triangles[scene_count].one;
  box_max = triangles[scene_count].one;
  for (int i = scene_count; i < triangles.size(); i++)
  {
    for (Vector3 corner : {triangles[i].one, triangles[i].two, triangles[i].three})
    {
      box_min = Vector3{min(box_min.x, corner.x), min(box_min.y, corner.y), min(box_min.z, corner.z)};
      box_max = Vector3{max(box_max.x, corner.x), max(box_max.y, corner.y), max(box_max.z, corner.z)};
    }
  }

  cout << "Scene has " << triangles.size() << " triangles" << endl;

  // Start the clock to see how long the render takes
  auto start = chrono::steady_clock::now();

  if (use_threads)
  {
    // One thread per core, each taking every Nth row so the busy rows (Web-Slinger) get shared out
    int thread_count = thread::hardware_concurrency();
    if (thread_count == 0)
      thread_count = 1;
    vector<thread> threads;
    for (int i = 0; i < thread_count; i++)
      threads.push_back(thread(render_rows, i, thread_count));

    // Wait for every thread to finish its rows
    for (thread &t : threads)
      t.join();
    cout << "Rendered with " << thread_count << " threads" << endl;
  }
  else
  {
    // One core does every row
    render_rows(0, 1);
  }

  auto end = chrono::steady_clock::now();
  cout << "Render took " << chrono::duration<float>(end - start).count() << " s" << endl;

  /// Write the final image as a png
  stbi_write_png("image.png", w, h, 3, pixels, w * 3);
  return 0;
}
