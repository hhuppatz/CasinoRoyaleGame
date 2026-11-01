#include "systems/collision_detection_system.hpp"
#include "components/entity_state.hpp"
#include "components/inventory.hpp"
#include "components/item.hpp"
#include "components/rigidbody.hpp"
#include "components/transform.hpp"
#include "help_functions.hpp"
#include "systems/jump_system.hpp"
#include <SFML/Graphics/Rect.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <utility>

// When two boxes start and stop overlapping on one axis, as fractions of the
// frame. offset is box 1's position minus box 2's at their last positions and
// move is how much the offset changed this frame; the boxes overlap while the
// offset is between -size1 and size2
static std::pair<float, float> overlap_window(float offset, float move, float size1, float size2) {
    constexpr float inf = std::numeric_limits<float>::infinity();
    if (move == 0.0f) {
        return offset > -size1 && offset < size2 ? std::pair{-inf, inf} : std::pair{inf, -inf};
    }
    float start = (-size1 - offset) / move;
    float end = (size2 - offset) / move;
    return {std::min(start, end), std::max(start, end)};
}

void collision_detection_system::update(jump_system &jump_system) {
    // First pass: Update hitboxes to align with current transform
    // NOTE: We update hitboxes for ALL entities (including remote ones) because
    // other systems (like inventory_system) need accurate hitbox positions
    for (auto &entity : entities) {
        auto &entity_state_comp = g_conductor.get_component<entity_state>(entity);
        auto &transform_comp = g_conductor.get_component<transform>(entity);
        auto &rigidbody_comp = g_conductor.get_component<rigidbody>(entity);
        if (!entity_state_comp.is_active || !rigidbody_comp.can_collide) {
            continue;
        }

        // Sync hitbox with transform: position and scale
        rigidbody_comp.Hitbox.setPosition({transform_comp.position[0], transform_comp.position[1]});
        // Calculate actual size by multiplying base_size by scale
        float actualWidth = rigidbody_comp.base_size[0] * transform_comp.scale[0];
        float actualHeight = rigidbody_comp.base_size[1] * transform_comp.scale[1];
        rigidbody_comp.Hitbox.setSize({actualWidth, actualHeight});
    }

    // Moves an entity along one axis (0 is x, 1 is y) out of a contact and
    // stops its movement into the contact
    auto separate = [&jump_system](entity ent, transform &transform_comp, rigidbody &rigidbody_comp, int axis, float distance) {
        transform_comp.position[axis] += distance;
        rigidbody_comp.Hitbox.setPosition({transform_comp.position[0], transform_comp.position[1]});
        if (axis == 0) {
            rigidbody_comp.velocity[0] = 0.0f;
        } else if (rigidbody_comp.velocity[1] * distance < 0.0f) {
            // Pushed up while falling means it landed
            if (rigidbody_comp.velocity[1] > 0.0f) {
                jump_system.reset_jump(ent);
            }
            rigidbody_comp.velocity[1] = 0.0f;
        }
    };

    // Second pass: Collision detection and resolution
    for (auto it1 = entities.begin(); it1 != entities.end(); ++it1) {
        auto &entity1 = *it1;
        auto &transform1 = g_conductor.get_component<transform>(entity1);
        auto &rigidbody1 = g_conductor.get_component<rigidbody>(entity1);
        auto &entity_state_comp1 = g_conductor.get_component<entity_state>(entity1);
        if (!entity_state_comp1.is_active || !rigidbody1.can_collide) {
            continue;
        }

        // Calculate actual size by multiplying base_size by scale
        float w1 = rigidbody1.base_size[0] * transform1.scale[0];
        float h1 = rigidbody1.base_size[1] * transform1.scale[1];

        for (auto it2 = std::next(it1); it2 != entities.end(); ++it2) {
            auto &entity2 = *it2;
            auto &transform2 = g_conductor.get_component<transform>(entity2);
            auto &rigidbody2 = g_conductor.get_component<rigidbody>(entity2);
            auto &entity_state_comp2 = g_conductor.get_component<entity_state>(entity2);
            if (!entity_state_comp2.is_active || !rigidbody2.can_collide) {
                continue;
            }

            // Items pass through anything that can pick them up, so the
            // inventory system sees the overlap instead of a resolved contact
            if ((g_conductor.has_component<item>(entity1) && g_conductor.has_component<inventory>(entity2)) ||
                (g_conductor.has_component<item>(entity2) && g_conductor.has_component<inventory>(entity1))) {
                continue;
            }

            // Read positions per pair, since an earlier pair may have moved entity1
            float lastX1 = transform1.last_position[0];
            float lastY1 = transform1.last_position[1];
            float x1 = transform1.position[0];
            float y1 = transform1.position[1];
            float lastX2 = transform2.last_position[0];
            float lastY2 = transform2.last_position[1];
            float x2 = transform2.position[0];
            float y2 = transform2.position[1];
            // Rounding can leave a resting entity slightly off its last
            // position, so movement too small to see doesn't count
            bool entity1Moved = std::fabs(x1 - lastX1) > 1e-3f || std::fabs(y1 - lastY1) > 1e-3f;
            bool entity2Moved = std::fabs(x2 - lastX2) > 1e-3f || std::fabs(y2 - lastY2) > 1e-3f;

            // Skip collision check if neither entity has moved (both are stationary)
            if (!entity1Moved && !entity2Moved) {
                continue;
            }

            // Calculate actual size by multiplying base_size by scale
            float w2 = rigidbody2.base_size[0] * transform2.scale[0];
            float h2 = rigidbody2.base_size[1] * transform2.scale[1];

            // Test the whole frame's movement rather than where the entities
            // ended up, so a fast mover that passes right through still collides
            auto [enterX, exitX] = overlap_window(lastX1 - lastX2, (x1 - lastX1) - (x2 - lastX2), w1, w2);
            auto [enterY, exitY] = overlap_window(lastY1 - lastY2, (y1 - lastY1) - (y2 - lastY2), h1, h2);
            float enter = std::max(enterX, enterY);
            bool wasColliding = enter < 0.0f;
            // Skip pairs that never overlapped this frame, or that started
            // overlapped and have since separated
            if (wasColliding ? !rectanglesIntersect(x1, y1, w1, h1, x2, y2, w2, h2)
                             : enter >= std::min({exitX, exitY, 1.0f})) {
                continue;
            }

            // How far entity1 has to move up, down, left or right to clear entity2
            float overlapTop = y1 + h1 - y2;
            float overlapBottom = y2 + h2 - y1;
            float overlapLeft = x1 + w1 - x2;
            float overlapRight = x2 + w2 - x1;

            // Pick the axis, and how far entity1 moves towards negative on it
            // relative to entity2 (a negative push moves it the other way)
            bool alongY;
            float push;
            if (wasColliding) {
                // Already overlapping last frame, so take the shallowest way out
                alongY = std::min(overlapTop, overlapBottom) <= std::min(overlapLeft, overlapRight);
                push = alongY ? (overlapTop < overlapBottom ? overlapTop : -overlapBottom)
                              : (overlapLeft < overlapRight ? overlapLeft : -overlapRight);
            } else {
                // Back out the way they came in, on the axis that met last. The
                // shallowest way out is the far side once a mover is past halfway
                alongY = enterY >= enterX;
                push = alongY ? (lastY1 < lastY2 ? overlapTop : -overlapBottom)
                              : (lastX1 < lastX2 ? overlapLeft : -overlapRight);
            }

            float totalMass = rigidbody1.Mass + rigidbody2.Mass;
            if (totalMass <= 0.0f) {
                continue;
            }
            float share1;
            float share2;
            if (!entity1Moved || !entity2Moved) {
                // Only one moved, so it takes the whole push. Splitting by mass
                // here would leave it resting slightly inside a still entity
                share1 = entity1Moved ? 1.0f : 0.0f;
                share2 = entity2Moved ? 1.0f : 0.0f;
            } else {
                // The lighter entity takes more of the push
                share1 = rigidbody2.Mass / totalMass;
                share2 = rigidbody1.Mass / totalMass;
                if (!wasColliding) {
                    // Just met, so the one that moved further takes more too
                    float moveMag1 = std::hypot(x1 - lastX1, y1 - lastY1);
                    float moveMag2 = std::hypot(x2 - lastX2, y2 - lastY2);
                    share1 *= moveMag1 / (moveMag1 + moveMag2);
                    share2 *= moveMag2 / (moveMag1 + moveMag2);
                }
            }

            int axis = alongY ? 1 : 0;
            if (share1 != 0.0f) {
                separate(entity1, transform1, rigidbody1, axis, -push * share1);
            }
            if (share2 != 0.0f) {
                separate(entity2, transform2, rigidbody2, axis, push * share2);
            }
        }
    }
}
