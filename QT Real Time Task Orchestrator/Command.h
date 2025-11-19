#ifndef COMMAND_H
#define COMMAND_H

#include <memory>
#include <vector>
#include <string>

// תבנית Command - פקודה בסיסית
class Command {
public:
    virtual ~Command() = default;
    
    virtual void execute() = 0;
    virtual void undo() = 0;
    virtual std::string getDescription() const = 0;
    virtual bool canUndo() const { return false; }
};

using CommandPtr = std::shared_ptr<Command>;

// Command Manager - מנהל פקודות עם Undo/Redo
class CommandManager {
public:
    void executeCommand(CommandPtr command) {
        command->execute();
        
        if (command->canUndo()) {
            // הוספה להיסטוריית ה-undo
            undo_stack_.push_back(command);
            
            // ניקוי ה-redo stack
            redo_stack_.clear();
            
            // הגבלת גודל ההיסטוריה
            if (undo_stack_.size() > max_history_size_) {
                undo_stack_.erase(undo_stack_.begin());
            }
        }
    }

    bool canUndo() const {
        return !undo_stack_.empty();
    }

    bool canRedo() const {
        return !redo_stack_.empty();
    }

    void undo() {
        if (!canUndo()) {
            return;
        }

        auto command = undo_stack_.back();
        undo_stack_.pop_back();
        
        command->undo();
        
        redo_stack_.push_back(command);
    }

    void redo() {
        if (!canRedo()) {
            return;
        }

        auto command = redo_stack_.back();
        redo_stack_.pop_back();
        
        command->execute();
        
        undo_stack_.push_back(command);
    }

    std::string getLastCommandDescription() const {
        if (undo_stack_.empty()) {
            return "No commands";
        }
        return undo_stack_.back()->getDescription();
    }

    void clear() {
        undo_stack_.clear();
        redo_stack_.clear();
    }

private:
    std::vector<CommandPtr> undo_stack_;
    std::vector<CommandPtr> redo_stack_;
    size_t max_history_size_ = 50;
};

#endif // COMMAND_H
