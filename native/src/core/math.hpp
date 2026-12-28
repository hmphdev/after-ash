#pragma once
#include <cmath>
#include <algorithm>

namespace aa {

struct Vec2 {
  float x = 0, y = 0;
  Vec2() = default; Vec2(float x_, float y_) : x(x_), y(y_) {}
  Vec2 operator+(const Vec2& o) const { return {x+o.x, y+o.y}; }
  Vec2 operator-(const Vec2& o) const { return {x-o.x, y-o.y}; }
  Vec2 operator*(float s) const { return {x*s, y*s}; }
};

struct Vec3 {
  float x = 0, y = 0, z = 0;
  Vec3() = default; Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
  Vec3 operator+(const Vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
  Vec3 operator-(const Vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
  Vec3 operator*(float s) const { return {x*s, y*s, z*s}; }
  Vec3 operator/(float s) const { return {x/s, y/s, z/s}; }
  Vec3 operator-() const { return {-x,-y,-z}; }
  Vec3& operator+=(const Vec3& o){ x+=o.x; y+=o.y; z+=o.z; return *this; }
  Vec3& operator-=(const Vec3& o){ x-=o.x; y-=o.y; z-=o.z; return *this; }
  float dot(const Vec3& o) const { return x*o.x + y*o.y + z*o.z; }
  Vec3 cross(const Vec3& o) const { return {y*o.z-z*o.y, z*o.x-x*o.z, x*o.y-y*o.x}; }
  float length() const { return std::sqrt(x*x+y*y+z*z); }
  Vec3 normalized() const { float l=length(); return l>1e-9f ? (*this)/l : Vec3{0,1,0}; }
  float operator[](int i) const { return i==0?x:i==1?y:z; }
  float& operator[](int i) { return i==0?x:i==1?y:z; }
};

inline Vec3 operator*(float s, const Vec3& v){ return v*s; }
inline float clampf(float v, float a, float b){ return std::max(a, std::min(b, v)); }
inline float lerpf(float a, float b, float t){ return a + (b-a)*t; }
inline float wrapAngle(float a){
  while(a > 3.14159265f) a -= 6.2831853f;
  while(a < -3.14159265f) a += 6.2831853f;
  return a;
}
inline float approachAngle(float a, float b, float maxStep){
  float d = wrapAngle(b-a);
  if(d > maxStep) d = maxStep; else if(d < -maxStep) d = -maxStep;
  return a + d;
}

/* Column-major 4x4, API-compatible with glm/glm-style upload (gl.uniformMatrix4fv with transpose=GL_FALSE). */
struct Mat4 {
  float m[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  static Mat4 identity(){ return Mat4{}; }
  static Mat4 multiply(const Mat4& a, const Mat4& b){
    Mat4 r; for(int c=0;c<4;c++) for(int rw=0;rw<4;rw++){
      float s=0; for(int k=0;k<4;k++) s += a.m[k*4+rw]*b.m[c*4+k];
      r.m[c*4+rw]=s;
    } return r;
  }
  Mat4 operator*(const Mat4& o) const { return multiply(*this, o); }
  static Mat4 perspective(float fovYRad, float aspect, float nearP, float farP){
    Mat4 r{}; float t = 1.0f/std::tan(fovYRad*.5f);
    r.m[0]=t/aspect; r.m[5]=t; r.m[10]=(farP+nearP)/(nearP-farP); r.m[11]=-1;
    r.m[14]=(2.f*farP*nearP)/(nearP-farP); r.m[15]=0;
    return r;
  }
  static Mat4 ortho(float l,float rt,float b,float tp,float n,float f){
    Mat4 r{};
    r.m[0]=2.f/(rt-l); r.m[5]=2.f/(tp-b); r.m[10]=-2.f/(f-n);
    r.m[12]=-(rt+l)/(rt-l); r.m[13]=-(tp+b)/(tp-b); r.m[14]=-(f+n)/(f-n);
    return r;
  }
  /* Right-handed lookAt (glm-style): f = normalize(target-eye),
     s = normalize(cross(f, up)) (right), u = cross(s, f) (up).
     View rows are s / u / -f, so the camera looks down -Z and det = +1. */
  static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up){
    Vec3 f = (target-eye).normalized();
    Vec3 s = f.cross(up).normalized();
    Vec3 u = s.cross(f);
    Mat4 r{};
    r.m[0]=s.x;  r.m[4]=s.y;  r.m[8]=s.z;   r.m[12]=-s.dot(eye);
    r.m[1]=u.x;  r.m[5]=u.y;  r.m[9]=u.z;   r.m[13]=-u.dot(eye);
    r.m[2]=-f.x; r.m[6]=-f.y; r.m[10]=-f.z; r.m[14]=f.dot(eye);
    r.m[3]=0; r.m[7]=0; r.m[11]=0; r.m[15]=1;
    return r;
  }
  /* Euler XYZ (radians), scale applied in local space. */
  static Mat4 fromTRS(const Vec3& pos, const Vec3& eulerRad, const Vec3& scale){
    float cx=std::cos(eulerRad.x), sx=std::sin(eulerRad.x);
    float cy=std::cos(eulerRad.y), sy=std::sin(eulerRad.y);
    float cz=std::cos(eulerRad.z), sz=std::sin(eulerRad.z);
    Mat4 rx{}; rx.m[5]=cx; rx.m[6]=sx; rx.m[9]=-sx; rx.m[10]=cx;
    Mat4 ry{}; ry.m[0]=cy; ry.m[2]=-sy; ry.m[8]=sy; ry.m[10]=cy;
    Mat4 rz{}; rz.m[0]=cz; rz.m[1]=sz; rz.m[4]=-sz; rz.m[5]=cz;
    Mat4 sc{}; sc.m[0]=scale.x; sc.m[5]=scale.y; sc.m[10]=scale.z;
    Mat4 tr{}; tr.m[12]=pos.x; tr.m[13]=pos.y; tr.m[14]=pos.z;
    return tr * (rz * ry * rx * sc);
  }
  Vec3 transformPoint(const Vec3& p) const {
    float x=m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12];
    float y=m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13];
    float z=m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14];
    float w=m[3]*p.x+m[7]*p.y+m[11]*p.z+m[15];
    return w==0?Vec3{x,y,z}:Vec3{x/w,y/w,z/w};
  }
};

} // namespace aa
