#ifndef TREE_H
#define TREE_H
#include <iostream>
#include <vector>
#include <string>

template <typename T>
struct Node {
    T data;
    std::vector<Node<T>*> children;

    // Constructor
    Node() : data( NULL) {}
    Node(T val) : data(val) {}

    // Helper method to attach a child node of the same type
    Node<T>* addChild(Node<T>* child) {
        children.push_back(child);
        return child;
    }
};

// Templated print function
template <typename T>
void printTree(Node<T>* root, int depth = 0)
{
    if (root == nullptr)
        return;

    for (int i = 0; i < depth; i++)
        std::cout << "    ";

    std::cout << "- " << root->data.lexeme << "\n";

    for (Node<T>* child : root->children)
    {
        printTree(child, depth + 1);
    }
}

// Templated memory cleanup
template <typename T>
void deleteTree(Node<T>* root) {
    if (root == nullptr) return;
    for (Node<T>* child : root->children) {
        deleteTree(child);
    }
    delete root;
}
#endif

