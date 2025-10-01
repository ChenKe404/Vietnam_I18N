#ifndef GAME_LISTNODE_H
#define GAME_LISTNODE_H

template <typename T>
struct ListNode
{
	ListNode* prev;
	T* cur;
	ListNode* next;
};

#endif // !GAME_LISTNODE_H
