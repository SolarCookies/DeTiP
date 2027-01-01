#pragma once

// ds_binarytree, native: red black trees mapping a key to a 31 bit value, keyed by 32 bits (dsBinaryTree_s) or by 64
// bits (dsBinaryTree64_s), their nodes from a page list and their path stack a dsList2_s of node Ptrs.

#include <cstdint>

#include "game/ds/ds_types.h"

namespace detip::native::ds {

dsBinaryTreeNode_s* dsBinaryTreeAddNode(dsBinaryTree_s* tree, uint32_t comparisonValue, uint32_t dataValue);
dsBinaryTreeNode_s* meDelete(dsBinaryTree_s* tree, dsBinaryTreeNode_s* nodeToDelete);
dsBinaryTreeNode_s* meDeleteLeafNode(dsBinaryTree_s* tree, dsBinaryTreeNode_s* node, dsBinaryTreeNode_s* parent);
void meRebalanceTree(dsBinaryTree_s* tree, dsBinaryTreeNode_s* node);
void meDeleteRebalance(dsBinaryTree_s* tree, dsBinaryTreeNode_s* node, dsBinaryTreeNode_s* parent);

void dsBinaryTree64Construct(dsBinaryTree64_s* tree, uint32_t initialNodes);
dsBinaryTree64Node_s* dsBinaryTree64AddNode(dsBinaryTree64_s* tree, uint64_t comparisonValue, uint32_t dataValue);
void dsBinaryTree64DeleteNode(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* nodeToDelete);
dsBinaryTree64Node_s* meDelete64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* nodeToDelete);
dsBinaryTree64Node_s* meDeleteLeafNode64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* node, dsBinaryTree64Node_s* parent);
void meRebalanceTree64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* node);
void meDeleteRebalance64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* node, dsBinaryTree64Node_s* parent);

}  // namespace detip::native::ds
